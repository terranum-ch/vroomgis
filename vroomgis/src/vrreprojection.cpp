#include "vrreprojection.h"

#include <cmath>
#include <string>

#include "cpl_string.h"
#include "gdal_utils.h"
#include "vrtempoutput.h"

namespace {

// Used for DEMs without nodata value
constexpr double kDefaultNoData = -9999.0;

wxString GetGDALError() {
    return wxString::FromUTF8(CPLGetLastErrorMsg());
}

const char* GetResamplingName(vrReprojection::Resampling resampling) {
    switch (resampling) {
        case vrReprojection::Resampling::Nearest:
            return "near";
        case vrReprojection::Resampling::Bilinear:
            return "bilinear";
        case vrReprojection::Resampling::Average:
            return "average";
        case vrReprojection::Resampling::Cubic:
            break;
    }
    return "cubic";
}

bool AddSRS(CPLStringList& args, const char* option, const OGRSpatialReference& srs) {
    const char* const wkt_options[] = {"FORMAT=WKT2_2019", nullptr};
    const std::string wkt = srs.exportToWkt(wkt_options);
    if (wkt.empty()) {
        return false;
    }
    args.AddString(option);
    args.AddString(wkt.c_str());
    return true;
}

}  // namespace

bool vrReprojection::ParseEPSG(const wxString& text, OGRSpatialReference& srs) {
    wxString code_text = text.Strip(wxString::both).Upper();
    code_text.StartsWith("EPSG:", &code_text);
    long code = 0;
    if (!code_text.ToLong(&code) || code <= 0 || code > 999999) {
        return false;
    }
    CPLErrorHandlerPusher quiet(CPLQuietErrorHandler);
    OGRSpatialReference result;
    if (result.importFromEPSG(static_cast<int>(code)) != OGRERR_NONE ||
        (!result.IsProjected() && !result.IsGeographic())) {
        return false;
    }
    srs = result;
    return true;
}

wxString vrReprojection::GetSRSName(const OGRSpatialReference& srs) {
    if (srs.IsEmpty()) {
        return _("none");
    }
    const char* name = srs.GetName();
    return name != nullptr ? wxString::FromUTF8(name) : _("unknown");
}

wxString vrReprojection::GetSRSUnit(const OGRSpatialReference& srs) {
    if (srs.IsEmpty()) {
        return wxEmptyString;
    }
    const char* unit = nullptr;
    if (srs.IsGeographic()) {
        srs.GetAngularUnits(&unit);
    } else {
        srs.GetLinearUnits(&unit);
    }
    return unit != nullptr ? wxString::FromUTF8(unit) : _("unknown");
}

bool vrReprojection::_set_error(const wxString& message) {
    m_last_error = message;
    return false;
}

GDALDatasetUniquePtr vrReprojection::_open(const wxFileName& file, RasterInfo& info) {
    info = RasterInfo();
    info.file = file;
    info.file.MakeAbsolute();

    CPLErrorReset();
    GDALDatasetUniquePtr dataset(GDALDataset::Open(info.file.GetFullPath().utf8_str(),
                                                   GDAL_OF_RASTER | GDAL_OF_READONLY | GDAL_OF_VERBOSE_ERROR));
    if (!dataset) {
        _set_error(wxString::Format(_("The file isn't supported by GDAL: %s"), GetGDALError()));
        return nullptr;
    }
    // old C2D files have their own format, new ones are GeoTIFF
    if ((dataset->GetDriver() != nullptr && EQUAL(dataset->GetDriver()->GetDescription(), "C2D")) ||
        dataset->GetMetadataItem("C2D_ALGORITHM") != nullptr || info.file.GetExt().Lower() == "c2d") {
        _set_error(_("Coltop files can't be reprojected: reproject the DEM and build the Coltop raster again."));
        return nullptr;
    }
    info.width = dataset->GetRasterXSize();
    info.height = dataset->GetRasterYSize();
    info.bands = dataset->GetRasterCount();
    if (info.bands == 0) {
        _set_error(_("The file doesn't contain any raster band."));
        return nullptr;
    }

    GDALRasterBand* band = dataset->GetRasterBand(1);
    info.type = band->GetRasterDataType();
    info.has_color_table = band->GetColorTable() != nullptr;
    int has_nodata = FALSE;
    info.nodata = band->GetNoDataValue(&has_nodata);
    info.has_nodata = has_nodata != FALSE;
    info.has_alpha = dataset->GetRasterBand(info.bands)->GetColorInterpretation() == GCI_AlphaBand;

    const OGRSpatialReference* srs = dataset->GetSpatialRef();
    GDALGeoTransform gt;
    if (dataset->GetGeoTransform(gt) == CE_None) {
        info.pixel_width = std::hypot(gt[1], gt[4]);
        info.pixel_height = std::hypot(gt[2], gt[5]);
    } else if (dataset->GetGCPCount() > 0) {
        srs = dataset->GetGCPSpatialRef();
    } else {
        _set_error(_("The file isn't georeferenced."));
        return nullptr;
    }
    if (srs != nullptr) {
        info.srs = *srs;
    }
    return dataset;
}

bool vrReprojection::ReadInfo(const wxFileName& file, RasterInfo& info) {
    m_last_error.Clear();
    // errors are returned to the caller, not displayed
    CPLErrorHandlerPusher quiet(CPLQuietErrorHandler);
    return _open(file, info) != nullptr;
}

// Arguments of gdalwarp, except the output format
bool vrReprojection::_get_warp_args(const RasterInfo& info, const Options& options, CPLStringList& args) {
    if (options.dst_srs.IsEmpty()) {
        return _set_error(_("Select the output projection."));
    }
    if (options.src_srs.IsEmpty() && info.srs.IsEmpty()) {
        return _set_error(_("The file has no projection, select the input projection."));
    }
    if (!std::isfinite(options.resolution) || options.resolution < 0) {
        return _set_error(_("The pixel size must be greater than 0."));
    }

    if (!options.src_srs.IsEmpty() && !AddSRS(args, "-s_srs", options.src_srs)) {
        return _set_error(_("The input projection isn't valid."));
    }
    if (!AddSRS(args, "-t_srs", options.dst_srs)) {
        return _set_error(_("The output projection isn't valid."));
    }
    args.AddString("-novshift");
    if (options.resolution > 0) {
        args.AddString("-tr");
        args.AddString(CPLSPrintf("%.17g", options.resolution));
        args.AddString(CPLSPrintf("%.17g", options.resolution));
    }

    const Resampling resampling = info.has_color_table ? Resampling::Nearest : options.resampling;
    args.AddString("-r");
    args.AddString(GetResamplingName(resampling));

    if (info.IsDEM()) {
        GDALDataType type = info.type;
        if (resampling != Resampling::Nearest && GDALDataTypeIsInteger(type)) {
            type = GDALGetDataTypeSizeBits(type) <= 16 ? GDT_Float32 : GDT_Float64;
        }
        const double nodata = info.has_nodata ? info.nodata : kDefaultNoData;
        if (!GDALIsValueInRangeOf(nodata, type)) {
            type = GDALDataTypeUnionWithValue(type, nodata, FALSE);
        }
        args.AddString("-ot");
        args.AddString(GDALGetDataTypeName(type));
        args.AddString("-dstnodata");
        args.AddString(CPLSPrintf("%.17g", nodata));
    } else if (!info.has_nodata && !info.has_alpha && !info.has_color_table) {
        args.AddString("-dstalpha");
    }
    return true;
}

bool vrReprojection::GetOutputInfo(const wxFileName& input, const Options& options, OutputInfo& info) {
    m_last_error.Clear();
    info = OutputInfo();
    CPLErrorHandlerPusher quiet(CPLQuietErrorHandler);

    RasterInfo raster;
    GDALDatasetUniquePtr source = _open(input, raster);
    CPLStringList args;
    if (!source || !_get_warp_args(raster, options, args)) {
        return false;
    }

    // a virtual raster has the same size as the GeoTIFF, and no pixel is computed
    args.AddString("-of");
    args.AddString("VRT");
    CPLErrorReset();
    GDALWarpAppOptions* warp_options = GDALWarpAppOptionsNew(args.List(), nullptr);
    GDALDatasetH source_handle = GDALDataset::ToHandle(source.get());
    GDALDatasetUniquePtr warped;
    if (warp_options != nullptr) {
        warped.reset(GDALDataset::FromHandle(GDALWarp("", nullptr, 1, &source_handle, warp_options, nullptr)));
        GDALWarpAppOptionsFree(warp_options);
    }
    GDALGeoTransform gt;
    if (!warped || warped->GetGeoTransform(gt) != CE_None) {
        return _set_error(wxString::Format(_("The file can't be reprojected: %s"), GetGDALError()));
    }
    info.width = warped->GetRasterXSize();
    info.height = warped->GetRasterYSize();
    info.pixel_width = gt[1];
    info.pixel_height = std::fabs(gt[5]);
    info.bytes = static_cast<double>(info.width) * info.height * warped->GetRasterCount() *
                 GDALGetDataTypeSizeBytes(warped->GetRasterBand(1)->GetRasterDataType());
    return true;
}

bool vrReprojection::Reproject(const wxFileName& input, const wxFileName& output, const Options& options,
                               GDALProgressFunc progress, void* progress_data) {
    m_last_error.Clear();
    if (!output.IsOk() || !output.HasName()) {
        return _set_error(_("No output file."));
    }
    CPLErrorHandlerPusher quiet(CPLQuietErrorHandler);

    RasterInfo raster;
    GDALDatasetUniquePtr source = _open(input, raster);
    CPLStringList args;
    if (!source || !_get_warp_args(raster, options, args)) {
        return false;
    }
    if (raster.file.SameAs(output)) {
        return _set_error(_("The output file must be different from the input file."));
    }

    // -multi must not be used: the progress function would be called from another thread.
    // OPTIMIZE_SIZE: writes whole blocks, otherwise compressed blocks are written several times.
    for (const char* arg : {"-of", "GTiff", "-co", "TILED=YES", "-co", "COMPRESS=DEFLATE", "-co", "BIGTIFF=IF_SAFER",
                            "-wo", "NUM_THREADS=ALL_CPUS", "-wo", "OPTIMIZE_SIZE=YES"}) {
        args.AddString(arg);
    }
    CPLErrorReset();
    GDALWarpAppOptions* warp_options = GDALWarpAppOptionsNew(args.List(), nullptr);
    if (warp_options == nullptr) {
        return _set_error(wxString::Format(_("The file can't be reprojected: %s"), GetGDALError()));
    }
    if (progress != nullptr) {
        GDALWarpAppOptionsSetProgress(warp_options, progress, progress_data);
    }

    vrTempOutput temp(output);
    GDALDatasetH source_handle = GDALDataset::ToHandle(source.get());
    // returns nullptr if the computation fails or is cancelled
    GDALDatasetH dataset = GDALWarp(temp.GetPath().utf8_str(), nullptr, 1, &source_handle, warp_options, nullptr);
    GDALWarpAppOptionsFree(warp_options);
    // closing writes the last blocks: it may fail too (disk full)
    if (dataset == nullptr || GDALClose(dataset) != CE_None) {
        if (CPLGetLastErrorNo() == CPLE_UserInterrupt) {
            return _set_error(_("Cancelled by the user."));
        }
        return _set_error(wxString::Format(_("Unable to create '%s': %s"), output.GetFullName(), GetGDALError()));
    }
    if (!temp.Commit()) {
        return _set_error(wxString::Format(_("Unable to write '%s'."), output.GetFullName()));
    }
    return true;
}
