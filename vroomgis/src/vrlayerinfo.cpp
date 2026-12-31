#include "vrlayerinfo.h"

#include <cmath>

#include "vrlayerraster.h"
#include "vrlayervector.h"

std::unique_ptr<vrLayerInfo> vrLayerInfo::Create(vrLayer* layer) {
    wxASSERT(layer);
    std::unique_ptr<vrLayerInfo> info;
    if (auto* raster = dynamic_cast<vrLayerRaster*>(layer)) {
        auto raster_info = std::make_unique<vrLayerInfoRaster>();
        if (raster->GetDatasetRef() != nullptr) {
            raster_info->Read(raster->GetDatasetRef());
        }
        info = std::move(raster_info);
    } else if (auto* vector = dynamic_cast<vrLayerVector*>(layer)) {
        auto vector_info = std::make_unique<vrLayerInfoVector>();
        if (vector->IsOK()) {
            vector_info->Read(vector);
        }
        info = std::move(vector_info);
    } else {
        info = std::make_unique<vrLayerInfo>();
    }

    info->name = layer->GetDisplayName().GetFullName();
    // ColtopGIS works on a temporary copy of the project: its path is meaningless for the user
    const vrDRIVERS_TYPE driver = layer->GetType();
    if (driver != vrDRIVER_VECTOR_MEMORY && driver != vrDRIVER_RASTER_MEMORY && driver != vrDRIVER_VECTOR_C2P) {
        info->file = layer->GetFileName();
    }
    return info;
}

void vrLayerInfo::_read_format(GDALDataset* dataset) {
    GDALDriver* driver = dataset != nullptr ? dataset->GetDriver() : nullptr;
    if (driver == nullptr) {
        return;
    }
    const char* long_name = driver->GetMetadataItem(GDAL_DMD_LONGNAME);
    format = wxString::FromUTF8(long_name != nullptr ? long_name : driver->GetDescription());
}

vrLayerInfo::Items vrLayerInfo::GetItems() const {
    Items items;
    items.emplace_back(_("Name"), name);
    if (file.IsOk()) {
        items.emplace_back(_("File"), file.GetFullPath());
    }
    if (!format.IsEmpty()) {
        items.emplace_back(_("Format"), format);
    }
    _add_items(items);

    wxString srs_text = GetSRSName(srs);
    const char* authority = srs.IsEmpty() ? nullptr : srs.GetAuthorityName(nullptr);
    const char* code = srs.IsEmpty() ? nullptr : srs.GetAuthorityCode(nullptr);
    if (authority != nullptr && code != nullptr) {
        srs_text += wxString::Format(" (%s:%s)", wxString::FromUTF8(authority), wxString::FromUTF8(code));
    }
    items.emplace_back(_("Coordinate system"), srs_text);

    if (extent.IsInit()) {
        const int decimals = srs.IsGeographic() ? 6 : 2;
        items.emplace_back(_("Extent X"),
                           wxString::Format("%.*f ; %.*f", decimals, extent.MinX, decimals, extent.MaxX));
        items.emplace_back(_("Extent Y"),
                           wxString::Format("%.*f ; %.*f", decimals, extent.MinY, decimals, extent.MaxY));
    }
    return items;
}

wxString vrLayerInfo::GetSRSName(const OGRSpatialReference& srs) {
    if (srs.IsEmpty()) {
        return _("none");
    }
    const char* name = srs.GetName();
    return name != nullptr ? wxString::FromUTF8(name) : _("unknown");
}

wxString vrLayerInfo::GetSRSUnit(const OGRSpatialReference& srs) {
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

/************************************ vrLayerInfoRaster ********************************************/
void vrLayerInfoRaster::Read(GDALDataset* dataset) {
    wxASSERT(dataset);
    _read_format(dataset);
    width = dataset->GetRasterXSize();
    height = dataset->GetRasterYSize();
    bands = dataset->GetRasterCount();
    if (bands > 0) {
        GDALRasterBand* band = dataset->GetRasterBand(1);
        type = band->GetRasterDataType();
        has_color_table = band->GetColorTable() != nullptr;
        int nodata_found = FALSE;
        nodata = band->GetNoDataValue(&nodata_found);
        has_nodata = nodata_found != FALSE;
        has_alpha = dataset->GetRasterBand(bands)->GetColorInterpretation() == GCI_AlphaBand;
    }

    const OGRSpatialReference* dataset_srs = dataset->GetSpatialRef();
    GDALGeoTransform gt;
    if (dataset->GetGeoTransform(gt) == CE_None) {
        georeferenced = true;
        pixel_width = std::hypot(gt[1], gt[4]);
        pixel_height = std::hypot(gt[2], gt[5]);
        // the four corners: the raster may be rotated
        for (int x : {0, width}) {
            for (int y : {0, height}) {
                extent.Merge(gt[0] + x * gt[1] + y * gt[2], gt[3] + x * gt[4] + y * gt[5]);
            }
        }
    } else if (dataset->GetGCPCount() > 0) {
        georeferenced = true;
        dataset_srs = dataset->GetGCPSpatialRef();
    }
    if (dataset_srs != nullptr) {
        srs = *dataset_srs;
    }
}

void vrLayerInfoRaster::_add_items(Items& items) const {
    items.emplace_back(_("Size"), wxString::Format(_("%d x %d pixels"), width, height));
    items.emplace_back(_("Bands"), wxString::Format("%d", bands));
    wxString type_text = wxString::FromUTF8(GDALGetDataTypeName(type));
    if (has_color_table) {
        type_text += ", " + _("colour table");
    }
    if (has_alpha) {
        type_text += ", " + _("transparency band");
    }
    items.emplace_back(_("Data type"), type_text);
    items.emplace_back(_("NoData value"), has_nodata ? wxString::Format("%.10g", nodata) : _("none"));
    if (pixel_width > 0) {
        items.emplace_back(_("Pixel size"),
                           wxString::Format("%.6g x %.6g %s", pixel_width, pixel_height, GetSRSUnit(srs)).Trim());
    } else {
        items.emplace_back(_("Georeferencing"), georeferenced ? _("control points") : _("none"));
    }
}

/************************************ vrLayerInfoVector ********************************************/
void vrLayerInfoVector::Read(vrLayerVector* layer) {
    wxASSERT(layer);
    OGRLayer* ogr_layer = layer->GetLayerRef();
    _read_format(ogr_layer->GetDataset());

    // the functions below work on the features selected by the spatial filter, or remove it
    std::unique_ptr<OGRGeometry> filter;
    if (const OGRGeometry* geometry = ogr_layer->GetSpatialFilter()) {
        filter.reset(geometry->clone());
    }
    ogr_layer->SetSpatialFilter(nullptr);

    feature_count = ogr_layer->GetFeatureCount();
    geometry_type = ogr_layer->GetGeomType();
    if (geometry_type == wkbUnknown) {
        geometry_type = layer->GetGeometryType();  // of the first feature
    }
    if (!layer->GetDataExtent(extent)) {
        extent = OGREnvelope();
    }
    ogr_layer->SetSpatialFilter(filter.get());

    const OGRFeatureDefn* definition = ogr_layer->GetLayerDefn();
    for (int i = 0; i < definition->GetFieldCount(); i++) {
        fields.Add(wxString::FromUTF8(definition->GetFieldDefn(i)->GetNameRef()));
    }
    if (const OGRSpatialReference* layer_srs = ogr_layer->GetSpatialRef()) {
        srs = *layer_srs;
    }
}

wxString vrLayerInfoVector::GetGeometryName(OGRwkbGeometryType type) {
    wxString text;
    switch (wkbFlatten(type)) {
        case wkbPoint:
            text = _("Point");
            break;
        case wkbLineString:
            text = _("Line");
            break;
        case wkbPolygon:
            text = _("Polygon");
            break;
        case wkbMultiPoint:
            text = _("Multipoint");
            break;
        case wkbMultiLineString:
            text = _("Multiline");
            break;
        case wkbMultiPolygon:
            text = _("Multipolygon");
            break;
        case wkbUnknown:
            return _("unknown");
        case wkbNone:
            return _("none");
        default:
            return wxString::FromUTF8(OGRGeometryTypeToName(type));
    }
    return wkbHasZ(type) ? text + " (3D)" : text;
}

void vrLayerInfoVector::_add_items(Items& items) const {
    items.emplace_back(_("Geometry"), GetGeometryName(geometry_type));
    items.emplace_back(_("Features"), wxString::Format("%lld", static_cast<long long>(feature_count)));
    wxString text = wxString::Format("%zu", fields.GetCount());
    if (!fields.IsEmpty()) {
        text += " (" + wxJoin(fields, ',', '\0') + ")";
        text.Replace(",", ", ");
    }
    items.emplace_back(_("Attributes"), text);
}
