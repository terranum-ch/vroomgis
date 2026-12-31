#ifndef _VR_LAYER_INFO_H_
#define _VR_LAYER_INFO_H_

// wxWidgets include
#include "wx/wxprec.h"
#ifndef WX_PRECOMP
#include <wx/wx.h>
#endif
#include <wx/filename.h>

#include <memory>
#include <utility>
#include <vector>

#include "gdal_priv.h"
#include "ogr_spatialref.h"
#include "ogrsf_frmts.h"

class vrLayer;
class vrLayerVector;

// Description of a layer: common part, and only part for the layers which are neither rasters nor vectors.
class vrLayerInfo {
  public:
    // name and value, ready to be displayed
    using Items = std::vector<std::pair<wxString, wxString>>;

    wxString name;
    wxFileName file;          // not valid if the layer is in memory, or stored in a ColtopGIS project
    wxString format;          // name of the GDAL driver
    OGRSpatialReference srs;  // empty if the layer has no coordinate system
    OGREnvelope extent;       // extent.IsInit() is false if the layer is empty or isn't georeferenced

    virtual ~vrLayerInfo() = default;

    // Never returns nullptr. The layer isn't modified.
    static std::unique_ptr<vrLayerInfo> Create(vrLayer* layer);

    Items GetItems() const;

    static wxString GetSRSName(const OGRSpatialReference& srs);
    // Unit of the horizontal coordinates
    static wxString GetSRSUnit(const OGRSpatialReference& srs);

  protected:
    // Items of the derived classes, displayed between the format and the coordinate system
    virtual void _add_items(Items& items) const {}
    void _read_format(GDALDataset* dataset);
};

class vrLayerInfoRaster : public vrLayerInfo {
  public:
    int width = 0;
    int height = 0;
    int bands = 0;
    GDALDataType type = GDT_Unknown;  // of the first band
    bool georeferenced = false;
    // pixel size in the unit of srs, 0 if the file is georeferenced by control points
    double pixel_width = 0;
    double pixel_height = 0;
    bool has_color_table = false;
    bool has_nodata = false;
    double nodata = 0;
    bool has_alpha = false;

    // Reads everything except the name and the file. Pixels aren't read.
    void Read(GDALDataset* dataset);

    // One band which isn't an 8 bits image or a classified map
    bool IsDEM() const {
        return bands == 1 && !has_color_table && GDALGetDataTypeSizeBits(type) > 8;
    }

  protected:
    void _add_items(Items& items) const override;
};

class vrLayerInfoVector : public vrLayerInfo {
  public:
    OGRwkbGeometryType geometry_type = wkbUnknown;
    GIntBig feature_count = 0;
    wxArrayString fields;

    // Reads everything except the name and the file
    void Read(vrLayerVector* layer);

    static wxString GetGeometryName(OGRwkbGeometryType type);

  protected:
    void _add_items(Items& items) const override;
};

#endif  // _VR_LAYER_INFO_H_
