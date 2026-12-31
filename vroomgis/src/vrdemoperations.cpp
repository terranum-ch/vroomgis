#include "vrdemoperations.h"

#include <cmath>

#include "cpl_string.h"
#include "cpl_vsi.h"
#include "gdal_utils.h"

namespace {

// Relative difference allowed between pixel sizes, text formats (ESRI ASCII...) contain rounded values.
constexpr double kResolutionTolerance = 1e-6;
// Shift allowed between two grids, in pixels
constexpr double kAlignmentTolerance = 0.01;
// Used when the files don't share a nodata value
constexpr double kDefaultNoData = -9999.0;

bool SameResolution(double a, double b) {
    return std::fabs(a - b) <= kResolutionTolerance * std::fabs(a);
}

bool SameNoData(double a, double b) {
    return a == b || (std::isnan(a) && std::isnan(b));
}

bool IsShifted(double origin, double reference, double resolution) {
    const double shift = (origin - reference) / resolution;
    return std::fabs(shift - std::round(shift)) > kAlignmentTolerance;
}

wxString GetSRSName(const OGRSpatialReference& srs) {
    if (srs.IsEmpty()) {
        return _("none");
    }
    const char* name = srs.GetName();
    return name != nullptr ? wxString::FromUTF8(name) : _("unknown");
}

wxString GetGDALError() {
    return wxString::FromUTF8(CPLGetLastErrorMsg());
}

}  // namespace

bool vrDEMOperations::_set_error(const wxString& message) {
    m_last_error = message;
    return false;
}

void vrDEMOperations::Clear() {
    m_files.clear();
    m_last_error.Clear();
}

bool vrDEMOperations::Contains(const wxFileName& file) const {
    for (const auto& info : m_files) {
        if (info.file.SameAs(file)) {
            return true;
        }
    }
    return false;
}

bool vrDEMOperations::AddFile(const wxFileName& file) {
    m_last_error.Clear();
    if (Contains(file)) {
        return _set_error(_("The file is already in the list."));
    }

    DEMInfo info;
    if (!_read_info(file, info) || !_check_compatible(info)) {
        return false;
    }
    m_files.push_back(info);
    return true;
}

bool vrDEMOperations::_read_info(const wxFileName& file, DEMInfo& info) {
    info.file = file;
    info.file.MakeAbsolute();

    // errors are returned to the caller, not displayed
    CPLErrorHandlerPusher quiet(CPLQuietErrorHandler);
    CPLErrorReset();
    GDALDatasetUniquePtr dataset(GDALDataset::Open(info.file.GetFullPath().utf8_str(),
                                                   GDAL_OF_RASTER | GDAL_OF_READONLY | GDAL_OF_VERBOSE_ERROR));
    if (!dataset) {
        return _set_error(wxString::Format(_("The file isn't supported by GDAL: %s"), GetGDALError()));
    }

    if (dataset->GetRasterCount() != 1) {
        return _set_error(wxString::Format(_("A DEM must have exactly one band, this file has %d bands."),
                                           dataset->GetRasterCount()));
    }

    GDALRasterBand* band = dataset->GetRasterBand(1);
    info.type = band->GetRasterDataType();
    if (info.type == GDT_Unknown || GDALDataTypeIsComplex(info.type)) {
        return _set_error(wxString::Format(_("The data type %s isn't supported for a DEM."),
                                           wxString::FromUTF8(GDALGetDataTypeName(info.type))));
    }
    if (band->GetColorTable() != nullptr) {
        return _set_error(_("The file has a colour table: it is an image or a classified map, not a DEM."));
    }

    if (dataset->GetGeoTransform(info.gt) != CE_None) {
        return _set_error(_("The file isn't georeferenced, its resolution is unknown."));
    }
    if (info.gt[2] != 0.0 || info.gt[4] != 0.0 || !(info.gt[1] > 0.0) || !(info.gt[5] < 0.0)) {
        return _set_error(_("Only north-up files are supported (no rotation)."));
    }

    if (const OGRSpatialReference* srs = dataset->GetSpatialRef()) {
        info.srs = *srs;
    }

    int has_nodata = FALSE;
    info.nodata = band->GetNoDataValue(&has_nodata);
    info.has_nodata = has_nodata != FALSE;
    return true;
}

bool vrDEMOperations::_check_compatible(const DEMInfo& info) {
    if (m_files.empty()) {
        return true;
    }
    const DEMInfo& reference = m_files.front();

    if (!SameResolution(reference.gt[1], info.gt[1]) || !SameResolution(reference.gt[5], info.gt[5])) {
        return _set_error(wxString::Format(_("The resolution is different: %g x %g instead of %g x %g ('%s')."),
                                           info.gt[1], -info.gt[5], reference.gt[1], -reference.gt[5],
                                           reference.file.GetFullName()));
    }

    // files without coordinate system can only be merged together
    bool same_srs = reference.srs.IsEmpty() && info.srs.IsEmpty();
    if (!reference.srs.IsEmpty() && !info.srs.IsEmpty()) {
        const char* const options[] = {"IGNORE_DATA_AXIS_TO_SRS_AXIS_MAPPING=YES",
                                       "CRITERION=EQUIVALENT_EXCEPT_AXIS_ORDER_GEOGCRS", nullptr};
        same_srs = reference.srs.IsSame(&info.srs, options) != FALSE;
    }
    if (!same_srs) {
        return _set_error(wxString::Format(_("The coordinate system is different: %s instead of %s ('%s')."),
                                           GetSRSName(info.srs), GetSRSName(reference.srs),
                                           reference.file.GetFullName()));
    }
    return true;
}

bool vrDEMOperations::IsGridAligned() const {
    for (const auto& info : m_files) {
        const GDALGeoTransform& reference = m_files.front().gt;
        if (IsShifted(info.gt[0], reference[0], reference[1]) || IsShifted(info.gt[3], reference[3], reference[5])) {
            return false;
        }
    }
    return true;
}

// Smallest type able to store the elevations of all the files and the nodata value.
void vrDEMOperations::_get_output_type(GDALDataType& type, double& nodata) const {
    type = m_files.front().type;
    nodata = kDefaultNoData;
    bool found = false;
    for (const auto& info : m_files) {
        type = GDALDataTypeUnion(type, info.type);
        if (!info.has_nodata) {
            continue;
        }
        if (!found) {
            nodata = info.nodata;
            found = true;
        } else if (!SameNoData(nodata, info.nodata)) {
            // the nodata value of a file (0 for example) may be a valid elevation in another one
            nodata = kDefaultNoData;
        }
    }
    if (!GDALIsValueInRangeOf(nodata, type)) {
        type = GDALDataTypeUnionWithValue(type, nodata, FALSE);
    }
}

// Virtual mosaic of all the files. Only file names are given to GDAL (not opened datasets): it limits the number of
// files opened at the same time, a DEM is often made of hundreds of tiles.
GDALDatasetUniquePtr vrDEMOperations::_build_mosaic(const wxString& vsimem_dir) {
    GDALDataType type;
    double nodata;
    _get_output_type(type, nodata);

    // GDALBuildVRT() needs homogeneous bands: describe each file as a grey band of the output type.
    CPLStringList translate_args;
    for (const char* arg : {"-of", "VRT", "-ot", GDALGetDataTypeName(type), "-colorinterp", "gray"}) {
        translate_args.AddString(arg);
    }
    GDALTranslateOptions* translate_options = GDALTranslateOptionsNew(translate_args.List(), nullptr);
    CPLStringList sources;
    for (const auto& info : m_files) {
        const wxString name = wxString::Format("%s/%d.vrt", vsimem_dir, sources.Count());
        GDALDatasetUniquePtr dataset(GDALDataset::Open(info.file.GetFullPath().utf8_str(),
                                                       GDAL_OF_RASTER | GDAL_OF_READONLY | GDAL_OF_VERBOSE_ERROR));
        GDALDatasetH vrt = nullptr;
        if (dataset) {
            vrt = GDALTranslate(name.utf8_str(), GDALDataset::ToHandle(dataset.get()), translate_options, nullptr);
        }
        if (vrt == nullptr) {
            _set_error(wxString::Format(_("Unable to read '%s': %s"), info.file.GetFullName(), GetGDALError()));
            GDALTranslateOptionsFree(translate_options);
            return nullptr;
        }
        GDALClose(vrt);
        sources.AddString(name.utf8_str());
    }
    GDALTranslateOptionsFree(translate_options);

    // -strict: fail instead of skipping a file. The coordinate systems were compared by _check_compatible().
    CPLStringList vrt_args;
    for (const char* arg :
         {"-strict", "-allow_projection_difference", "-resolution", "highest", "-r", "nearest", "-vrtnodata"}) {
        vrt_args.AddString(arg);
    }
    vrt_args.AddString(CPLSPrintf("%.17g", nodata));
    GDALBuildVRTOptions* vrt_options = GDALBuildVRTOptionsNew(vrt_args.List(), nullptr);
    GDALDatasetH mosaic = nullptr;
    if (vrt_options != nullptr) {
        mosaic = GDALBuildVRT((vsimem_dir + "/mosaic.vrt").utf8_str(), sources.Count(), nullptr, sources.List(),
                              vrt_options, nullptr);
        GDALBuildVRTOptionsFree(vrt_options);
    }
    if (mosaic == nullptr) {
        _set_error(wxString::Format(_("Unable to merge the files: %s"), GetGDALError()));
    }
    return GDALDatasetUniquePtr(GDALDataset::FromHandle(mosaic));
}

bool vrDEMOperations::_write_geotiff(GDALDataset* source, const wxFileName& output, GDALProgressFunc progress,
                                     void* progress_data) {
    GDALDriver* driver = GetGDALDriverManager()->GetDriverByName("GTiff");
    if (driver == nullptr) {
        return _set_error(_("The GeoTIFF driver isn't available."));
    }

    vrTempOutput temp(output);
    const bool is_float = GDALDataTypeIsFloating(source->GetRasterBand(1)->GetRasterDataType()) != FALSE;
    CPLStringList options;
    options.SetNameValue("TILED", "YES");
    options.SetNameValue("COMPRESS", "DEFLATE");
    options.SetNameValue("PREDICTOR", is_float ? "3" : "2");
    options.SetNameValue("BIGTIFF", "IF_SAFER");

    CPLErrorReset();
    GDALDataset* dataset = driver->CreateCopy(temp.GetPath().utf8_str(), source, FALSE, options.List(),
                                              progress != nullptr ? progress : GDALDummyProgress, progress_data);
    return _close_output(dataset, temp, output);
}

// Closes the dataset written into temp (nullptr if GDAL failed to create it) and replaces the output.
bool vrDEMOperations::_close_output(GDALDataset* dataset, vrTempOutput& temp, const wxFileName& output) {
    // closing writes the last blocks: it may fail too (disk full)
    if (dataset == nullptr || GDALClose(GDALDataset::ToHandle(dataset)) != CE_None) {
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

bool vrDEMOperations::Merge(const wxFileName& output, GDALProgressFunc progress, void* progress_data) {
    m_last_error.Clear();
    if (m_files.empty()) {
        return _set_error(_("No DEM to merge."));
    }
    if (!output.IsOk() || !output.HasName()) {
        return _set_error(_("No output file."));
    }
    if (Contains(output)) {
        return _set_error(_("The output file must be different from the input files."));
    }

    CPLErrorHandlerPusher quiet(CPLQuietErrorHandler);
    CPLErrorReset();

    if (m_files.size() == 1) {
        const wxFileName& file = m_files.front().file;
        GDALDatasetUniquePtr source(GDALDataset::Open(file.GetFullPath().utf8_str(),
                                                      GDAL_OF_RASTER | GDAL_OF_READONLY | GDAL_OF_VERBOSE_ERROR));
        if (!source) {
            return _set_error(wxString::Format(_("Unable to read '%s': %s"), file.GetFullName(), GetGDALError()));
        }
        return _write_geotiff(source.get(), output, progress, progress_data);
    }

    const wxString vsimem_dir = wxString::Format("/vsimem/vrdemoperations_%p", this);
    bool success = false;
    {
        GDALDatasetUniquePtr mosaic = _build_mosaic(vsimem_dir);
        success = mosaic && _write_geotiff(mosaic.get(), output, progress, progress_data);
    }
    VSIRmdirRecursive(vsimem_dir.utf8_str());
    return success;
}

bool vrDEMOperations::Hillshade(const wxFileName& input, const wxFileName& output, const HillshadeOptions& options,
                                GDALProgressFunc progress, void* progress_data) {
    m_last_error.Clear();
    if (!output.IsOk() || !output.HasName()) {
        return _set_error(_("No output file."));
    }
    DEMInfo info;
    if (!_read_info(input, info)) {
        return false;
    }
    if (info.file.SameAs(output)) {
        return _set_error(_("The output file must be different from the input file."));
    }

    CPLErrorHandlerPusher quiet(CPLQuietErrorHandler);
    CPLErrorReset();
    GDALDatasetUniquePtr source(GDALDataset::Open(info.file.GetFullPath().utf8_str(),
                                                  GDAL_OF_RASTER | GDAL_OF_READONLY | GDAL_OF_VERBOSE_ERROR));
    if (!source) {
        return _set_error(wxString::Format(_("Unable to read '%s': %s"), info.file.GetFullName(), GetGDALError()));
    }

    // No scale is given: GDAL computes it from the units of the coordinate system (degrees, feet...).
    // -compute_edges: without it, the pixels along the borders and around nodata areas are nodata.
    // The output isn't tiled: with TILED and COMPRESS, GDAL 3.13.3 uses an intermediate dataset which ignores some
    // nodata pixels (GDALGeneric3x3RasterBand::IReadBlock() doesn't shift its nodata flags with its lines).
    CPLStringList args;
    for (const char* arg : {"-of", "GTiff", "-co", "COMPRESS=DEFLATE", "-co", "PREDICTOR=2", "-co", "BIGTIFF=IF_SAFER",
                            "-compute_edges", "-alg"}) {
        args.AddString(arg);
    }
    args.AddString(options.algorithm == GradientAlgorithm::Horn ? "Horn" : "ZevenbergenThorne");
    args.AddString("-az");
    args.AddString(CPLSPrintf("%d", options.azimuth));
    args.AddString("-z");
    args.AddString(CPLSPrintf("%d", options.vertical_exaggeration));
    if (options.mode == HillshadeMode::Igor) {
        args.AddString("-igor");  // GDAL refuses -alt with -igor
    } else {
        args.AddString("-alt");
        args.AddString(CPLSPrintf("%d", options.altitude));
        if (options.mode == HillshadeMode::Combined) {
            args.AddString("-combined");
        }
    }

    GDALDEMProcessingOptions* dem_options = GDALDEMProcessingOptionsNew(args.List(), nullptr);
    if (dem_options == nullptr) {
        return _set_error(wxString::Format(_("Unable to compute the hillshade: %s"), GetGDALError()));
    }
    if (progress != nullptr) {
        GDALDEMProcessingOptionsSetProgress(dem_options, progress, progress_data);
    }
    vrTempOutput temp(output);
    CPLErrorReset();
    GDALDatasetH dataset = GDALDEMProcessing(temp.GetPath().utf8_str(), GDALDataset::ToHandle(source.get()),
                                             "hillshade", nullptr, dem_options, nullptr);
    GDALDEMProcessingOptionsFree(dem_options);
    // GDAL returns the incomplete dataset if the computation fails or is cancelled
    if (dataset != nullptr && CPLGetLastErrorType() == CE_Failure) {
        GDALClose(dataset);
        dataset = nullptr;
    }
    return _close_output(GDALDataset::FromHandle(dataset), temp, output);
}
