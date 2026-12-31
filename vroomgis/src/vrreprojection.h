#ifndef _VR_REPROJECTION_H_
#define _VR_REPROJECTION_H_

// wxWidgets include
#include "wx/wxprec.h"
#ifndef WX_PRECOMP
#include <wx/wx.h>
#endif
#include <wx/filename.h>

#include "gdal_priv.h"
#include "ogr_spatialref.h"

// Reprojects a raster (DEM or image) into a GeoTIFF, as gdalwarp does.
//
// Only the horizontal coordinates are transformed, elevations are never modified by a change of vertical datum.
// C2D files are refused: slopes and dip directions can't be interpolated, the DEM must be reprojected instead.
// The GDAL drivers must be registered before using this class.
class vrReprojection {
  public:
    enum class Resampling {
        Nearest,
        Bilinear,
        Cubic,
        Average
    };

    struct Options {
        OGRSpatialReference src_srs;  // empty: use the coordinate system of the file
        OGRSpatialReference dst_srs;
        double resolution = 0;                      // pixel size in the unit of dst_srs, 0: computed by GDAL
        Resampling resampling = Resampling::Cubic;  // ignored for files with a colour table: always Nearest
    };

    struct RasterInfo {
        wxFileName file;
        int width = 0;
        int height = 0;
        int bands = 0;
        GDALDataType type = GDT_Unknown;  // of the first band
        // pixel size in the unit of srs, 0 if the file is georeferenced by control points
        double pixel_width = 0;
        double pixel_height = 0;
        OGRSpatialReference srs;  // empty if the file has no coordinate system
        bool has_color_table = false;
        bool has_nodata = false;
        double nodata = 0;
        bool has_alpha = false;

        // One band which isn't an 8 bits image or a classified map
        bool IsDEM() const {
            return bands == 1 && !has_color_table && GDALGetDataTypeSizeBits(type) > 8;
        }
    };

    // Size of the raster written by Reproject()
    struct OutputInfo {
        int width = 0;
        int height = 0;
        double pixel_width = 0;
        double pixel_height = 0;
        double bytes = 0;  // uncompressed
    };

    // Accepts "2056" or "EPSG:2056". Returns false if the code is unknown, or isn't a projected or geographic system.
    static bool ParseEPSG(const wxString& text, OGRSpatialReference& srs);
    static wxString GetSRSName(const OGRSpatialReference& srs);
    // Unit of the horizontal coordinates
    static wxString GetSRSUnit(const OGRSpatialReference& srs);

    // Checks the file and reads its description
    bool ReadInfo(const wxFileName& file, RasterInfo& info);

    // Computes the output size without reprojecting the pixels
    bool GetOutputInfo(const wxFileName& input, const Options& options, OutputInfo& info);

    // Writes the GeoTIFF. Areas outside of the input are nodata for DEMs (-9999 if the input has no nodata value) and
    // transparent for images. DEMs with integer elevations are written as floating point values if they are
    // interpolated, rounding them would create steps. An existing output is replaced, but only once the new file is
    // complete: it is left untouched after an error or if the user cancels.
    bool Reproject(const wxFileName& input, const wxFileName& output, const Options& options,
                   GDALProgressFunc progress = nullptr, void* progress_data = nullptr);

    // Error of the last call, empty if it succeeded
    const wxString& GetLastError() const {
        return m_last_error;
    }

  private:
    wxString m_last_error;

    bool _set_error(const wxString& message);
    GDALDatasetUniquePtr _open(const wxFileName& file, RasterInfo& info);
    bool _get_warp_args(const RasterInfo& info, const Options& options, CPLStringList& args);
};

#endif  // _VR_REPROJECTION_H_
