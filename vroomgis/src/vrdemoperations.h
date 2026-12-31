#ifndef _VR_DEM_OPERATIONS_H_
#define _VR_DEM_OPERATIONS_H_

// wxWidgets include
#include "wx/wxprec.h"
#ifndef WX_PRECOMP
#include <wx/wx.h>
#endif
#include <wx/filename.h>

#include <vector>

#include "gdal_priv.h"
#include "ogr_spatialref.h"
#include "vrtempoutput.h"

// Operations on DEM: merges one or several files into a GeoTIFF, computes the hillshade of a file.
//
// Merge: files are checked when they are added: each one must be a DEM readable by GDAL (one numeric band, north-up
// georeferencing) with the same pixel size and the same coordinate system as the first file of the list.
// The GDAL drivers must be registered before using this class.
class vrDEMOperations {
  public:
    enum class GradientAlgorithm {
        Horn,
        ZevenbergenThorne
    };
    // Combined: slope shading blended with the oblique shading. Igor: lighter shading, doesn't use the altitude.
    enum class HillshadeMode {
        Standard,
        Combined,
        Igor
    };

    struct HillshadeOptions {
        int azimuth = 315;  // direction of the light in degrees, clockwise from the north
        int altitude = 45;  // of the light above the horizon in degrees, 1 to 90
        int vertical_exaggeration = 1;
        GradientAlgorithm algorithm = GradientAlgorithm::Horn;
        HillshadeMode mode = HillshadeMode::Standard;
    };

    // Checks the file and adds it to the list. If it is rejected, the list isn't modified and GetLastError() tells why.
    bool AddFile(const wxFileName& file);
    void Clear();

    size_t GetCount() const {
        return m_files.size();
    }
    // true if file is one of the files of the list
    bool Contains(const wxFileName& file) const;

    // false if some files are shifted by a fraction of pixel: merging them moves their pixels by up to half a pixel.
    bool IsGridAligned() const;

    // Writes the GeoTIFF. Where files overlap, the last valid elevation in the list order wins; areas without any
    // elevation are set to nodata. A single file is only converted. An existing output is replaced, but only once
    // the new file is complete: it is left untouched after an error or if the user cancels.
    bool Merge(const wxFileName& output, GDALProgressFunc progress = nullptr, void* progress_data = nullptr);

    // Writes the hillshade of input into a GeoTIFF (one byte per pixel: 1 to 255, 0 is nodata). The input must be a DEM
    // as defined above; the files added with AddFile() aren't used. The output is replaced as described for Merge().
    bool Hillshade(const wxFileName& input, const wxFileName& output, const HillshadeOptions& options,
                   GDALProgressFunc progress = nullptr, void* progress_data = nullptr);

    // Error of the last AddFile(), Merge() or Hillshade() call, empty if it succeeded
    const wxString& GetLastError() const {
        return m_last_error;
    }

  private:
    struct DEMInfo {
        wxFileName file;
        GDALGeoTransform gt;
        OGRSpatialReference srs;
        GDALDataType type = GDT_Unknown;
        bool has_nodata = false;
        double nodata = 0;
    };

    std::vector<DEMInfo> m_files;
    wxString m_last_error;

    bool _set_error(const wxString& message);
    bool _read_info(const wxFileName& file, DEMInfo& info);
    bool _check_compatible(const DEMInfo& info);
    void _get_output_type(GDALDataType& type, double& nodata) const;
    GDALDatasetUniquePtr _build_mosaic(const wxString& vsimem_dir);
    bool _write_geotiff(GDALDataset* source, const wxFileName& output, GDALProgressFunc progress, void* progress_data);
    bool _close_output(GDALDataset* dataset, vrTempOutput& temp, const wxFileName& output);
};

#endif  // _VR_DEM_OPERATIONS_H_
