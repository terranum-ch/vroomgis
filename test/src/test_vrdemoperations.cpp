// Tests for checking and merging DEM, and for creating hillshades (vrDEMOperations).

#include <gtest/gtest.h>

#include <cmath>
#include <functional>
#include <limits>
#include <vector>

#include "wx/wxprec.h"
#ifndef WX_PRECOMP
#include <wx/wx.h>
#endif
#include <wx/dir.h>
#include <wx/ffile.h>

#include "gdal_priv.h"
#include "ogr_spatialref.h"
#include "test_param.h"
#include "vrdemoperations.h"

namespace {

constexpr double kOriginX = 2600000.0;
constexpr double kOriginY = 1200000.0;

struct Tile {
    // position of the upper left corner, in pixels from the origin
    double col = 0;
    double row = 0;
    int width = 10;
    int height = 8;
    double resolution = 2.0;
    int epsg = 2056;  // 0: no coordinate system
    GDALDataType type = GDT_Float32;
    int bands = 1;
    bool has_nodata = false;
    double nodata = -9999;
    bool georeferenced = true;
    double rotation = 0;
    bool color_table = false;
};

// elevation at a pixel of the mosaic: unique for each pixel, whatever the tile it is read from
double Elevation(int col, int row) {
    return 500 + col + 100 * row;
}

int StopProgress(double, const char*, void*) {
    return FALSE;
}

struct Raster {
    int width = 0;
    int height = 0;
    GDALDataType type = GDT_Unknown;
    GDALGeoTransform gt;
    int epsg = 0;
    bool has_nodata = false;
    double nodata = 0;
    std::vector<double> data;

    double At(int col, int row) const {
        return data.at(static_cast<size_t>(row) * width + col);
    }
};

}  // namespace

class vrDEMOperationsTest : public ::testing::Test {
  public:
    wxString m_dir = GetTestOutputDir();
    wxFileName m_output = wxFileName(m_dir, "merged.tif");
    vrDEMOperations m_operations;

    void SetUp() override {
        GDALAllRegister();
        if (wxDirExists(m_dir)) {
            ASSERT_TRUE(wxFileName::Rmdir(m_dir, wxPATH_RMDIR_RECURSIVE));
        }
        ASSERT_TRUE(wxFileName::Mkdir(m_dir));
    }

    wxFileName Create(const wxString& name, const Tile& tile,
                      const std::function<double(int, int)>& elevation = Elevation) {
        wxFileName file(m_dir, name);
        GDALDriver* driver = GetGDALDriverManager()->GetDriverByName("GTiff");
        GDALDataset* dataset = driver->Create(file.GetFullPath().utf8_str(), tile.width, tile.height, tile.bands,
                                              tile.type, nullptr);
        EXPECT_NE(dataset, nullptr);
        if (tile.georeferenced) {
            double gt[6] = {kOriginX + tile.col * tile.resolution, tile.resolution, tile.rotation,
                            kOriginY - tile.row * tile.resolution, tile.rotation,   -tile.resolution};
            dataset->SetGeoTransform(gt);
        }
        if (tile.epsg != 0) {
            OGRSpatialReference srs;
            EXPECT_EQ(srs.importFromEPSG(tile.epsg), OGRERR_NONE);
            dataset->SetSpatialRef(&srs);
        }
        std::vector<double> data;
        for (int y = 0; y < tile.height; y++) {
            for (int x = 0; x < tile.width; x++) {
                data.push_back(elevation(static_cast<int>(tile.col) + x, static_cast<int>(tile.row) + y));
            }
        }
        for (int b = 1; b <= tile.bands; b++) {
            GDALRasterBand* band = dataset->GetRasterBand(b);
            if (tile.color_table) {
                GDALColorTable table;
                GDALColorEntry entry = {255, 0, 0, 255};
                table.SetColorEntry(0, &entry);
                band->SetColorTable(&table);
            }
            if (tile.has_nodata) {
                band->SetNoDataValue(tile.nodata);
            }
            EXPECT_EQ(band->RasterIO(GF_Write, 0, 0, tile.width, tile.height, data.data(), tile.width, tile.height,
                                     GDT_Float64, 0, 0, nullptr),
                      CE_None);
        }
        EXPECT_EQ(GDALClose(dataset), CE_None);
        return file;
    }

    wxFileName WriteText(const wxString& name, const wxString& text) {
        wxFileName file(m_dir, name);
        wxFFile stream(file.GetFullPath(), "w");
        EXPECT_TRUE(stream.Write(text));
        return file;
    }

    // ESRI ASCII grid covering the pixels 10 to 12 / 0 to 1 of the mosaic, without coordinate system
    wxFileName CreateASCII() {
        return WriteText("tile.asc", wxString::Format("ncols 3\nnrows 2\nxllcorner %.1f\nyllcorner %.1f\ncellsize 2\n"
                                                      "NODATA_value -9999\n510.5 511.5 512.5\n610.5 -9999 612.5\n",
                                                      kOriginX + 20, kOriginY - 4));
    }

    Raster Read(const wxFileName& file) {
        Raster raster;
        const char* const drivers[] = {"GTiff", nullptr};
        GDALDatasetUniquePtr dataset(
            GDALDataset::Open(file.GetFullPath().utf8_str(), GDAL_OF_RASTER | GDAL_OF_READONLY, drivers));
        if (!dataset) {
            ADD_FAILURE() << "not a GeoTIFF: " << file.GetFullPath();
            return raster;
        }
        EXPECT_EQ(dataset->GetRasterCount(), 1);
        raster.width = dataset->GetRasterXSize();
        raster.height = dataset->GetRasterYSize();
        EXPECT_EQ(dataset->GetGeoTransform(raster.gt), CE_None);
        if (dataset->GetSpatialRef() != nullptr) {
            const char* code = dataset->GetSpatialRef()->GetAuthorityCode(nullptr);
            raster.epsg = code != nullptr ? atoi(code) : -1;
        }
        GDALRasterBand* band = dataset->GetRasterBand(1);
        raster.type = band->GetRasterDataType();
        int has_nodata = FALSE;
        raster.nodata = band->GetNoDataValue(&has_nodata);
        raster.has_nodata = has_nodata != FALSE;
        raster.data.resize(static_cast<size_t>(raster.width) * raster.height);
        EXPECT_EQ(band->RasterIO(GF_Read, 0, 0, raster.width, raster.height, raster.data.data(), raster.width,
                                 raster.height, GDT_Float64, 0, 0, nullptr),
                  CE_None);
        return raster;
    }

    void Add(const wxFileName& file) {
        ASSERT_TRUE(m_operations.AddFile(file)) << m_operations.GetLastError();
    }

    void Merge() {
        ASSERT_TRUE(m_operations.Merge(m_output)) << m_operations.GetLastError();
    }

    void ExpectRejected(const wxFileName& file, const wxString& reason) {
        const size_t count = m_operations.GetCount();
        EXPECT_FALSE(m_operations.AddFile(file));
        EXPECT_TRUE(m_operations.GetLastError().Contains(reason)) << m_operations.GetLastError();
        EXPECT_EQ(m_operations.GetCount(), count);
    }

    // number of files in the test directory, to detect temporary files left behind
    size_t CountFiles() {
        wxArrayString files;
        return wxDir::GetAllFiles(m_dir, &files);
    }
};

// ---- merge ----

TEST_F(vrDEMOperationsTest, MergeFourTiles) {
    for (int i = 0; i < 4; i++) {
        Tile tile;
        tile.col = (i % 2) * 10;
        tile.row = (i / 2) * 8;
        Add(Create(wxString::Format("tile%d.tif", i), tile));
    }
    EXPECT_TRUE(m_operations.IsGridAligned());
    Merge();

    Raster raster = Read(m_output);
    ASSERT_EQ(raster.width, 20);
    ASSERT_EQ(raster.height, 16);
    EXPECT_EQ(raster.type, GDT_Float32);
    EXPECT_EQ(raster.epsg, 2056);
    EXPECT_EQ(raster.gt[0], kOriginX);
    EXPECT_EQ(raster.gt[1], 2.0);
    EXPECT_EQ(raster.gt[3], kOriginY);
    EXPECT_EQ(raster.gt[5], -2.0);
    for (int row = 0; row < raster.height; row++) {
        for (int col = 0; col < raster.width; col++) {
            ASSERT_EQ(raster.At(col, row), Elevation(col, row)) << col << " " << row;
        }
    }
    EXPECT_EQ(CountFiles(), 5u);
}

TEST_F(vrDEMOperationsTest, GapsAreNoData) {
    // none of the files has a nodata value: the gap must not become an elevation of 0 m
    Tile tile;
    Add(Create("a.tif", tile));
    tile.col = 15;
    Add(Create("b.tif", tile));
    Merge();

    Raster raster = Read(m_output);
    ASSERT_EQ(raster.width, 25);
    EXPECT_TRUE(raster.has_nodata);
    EXPECT_EQ(raster.nodata, -9999);
    EXPECT_EQ(raster.At(9, 0), Elevation(9, 0));
    EXPECT_EQ(raster.At(12, 3), -9999);
    EXPECT_EQ(raster.At(15, 0), Elevation(15, 0));
}

TEST_F(vrDEMOperationsTest, OverlapUsesLastValidElevation) {
    Tile tile;
    Add(Create("a.tif", tile, [](int, int) { return 1.0; }));
    tile.col = 5;
    tile.has_nodata = true;
    Add(Create("b.tif", tile, [](int col, int) { return col == 6 ? -9999.0 : 2.0; }));
    Merge();

    Raster raster = Read(m_output);
    ASSERT_EQ(raster.width, 15);
    EXPECT_EQ(raster.At(4, 0), 1.0);
    EXPECT_EQ(raster.At(5, 0), 2.0);
    EXPECT_EQ(raster.At(6, 0), 1.0);  // nodata in b.tif doesn't hide a.tif
    EXPECT_EQ(raster.At(14, 0), 2.0);
}

TEST_F(vrDEMOperationsTest, DifferentNoDataValues) {
    // 0 is nodata in the first file and a valid elevation in the second one
    Tile tile;
    tile.has_nodata = true;
    tile.nodata = 0;
    Add(Create("a.tif", tile, [](int col, int) { return col == 2 ? 0.0 : 10.0; }));
    tile.col = 10;
    tile.nodata = -32768;
    Add(Create("b.tif", tile, [](int col, int) { return col == 12 ? -32768.0 : 0.0; }));
    Merge();

    Raster raster = Read(m_output);
    EXPECT_EQ(raster.nodata, -9999);
    EXPECT_EQ(raster.At(0, 0), 10.0);
    EXPECT_EQ(raster.At(2, 0), -9999);
    EXPECT_EQ(raster.At(10, 0), 0.0);
    EXPECT_EQ(raster.At(12, 0), -9999);
}

TEST_F(vrDEMOperationsTest, SpecialNoDataValues) {
    // usual nodata values of the DEM made with ArcGIS and of floating point files
    for (double nodata :
         {-static_cast<double>(std::numeric_limits<float>::max()), std::numeric_limits<double>::quiet_NaN()}) {
        m_operations.Clear();
        Tile tile;
        tile.has_nodata = true;
        tile.nodata = nodata;
        Add(Create("a.tif", tile, [&](int col, int row) { return col == 2 ? nodata : Elevation(col, row); }));
        tile.col = 12;
        Add(Create("b.tif", tile));
        Merge();

        Raster raster = Read(m_output);
        EXPECT_EQ(raster.type, GDT_Float32);
        ASSERT_TRUE(raster.has_nodata);
        for (double value : {raster.nodata, raster.At(2, 0), raster.At(11, 0)}) {
            EXPECT_TRUE(std::isnan(nodata) ? std::isnan(value) : value == nodata) << value;
        }
        EXPECT_EQ(raster.At(3, 0), Elevation(3, 0));
        EXPECT_EQ(raster.At(12, 0), Elevation(12, 0));
    }
}

TEST_F(vrDEMOperationsTest, DifferentDataTypes) {
    Tile tile;
    tile.type = GDT_Int16;
    Add(Create("a.tif", tile));
    tile.type = GDT_Float32;
    tile.col = 10;
    Add(Create("b.tif", tile, [](int col, int row) { return Elevation(col, row) + 0.25; }));
    Merge();

    Raster raster = Read(m_output);
    EXPECT_EQ(raster.type, GDT_Float32);
    EXPECT_EQ(raster.At(9, 7), Elevation(9, 7));
    EXPECT_EQ(raster.At(10, 7), Elevation(10, 7) + 0.25);
}

TEST_F(vrDEMOperationsTest, UnsignedTypeCanStoreNoData) {
    Tile tile;
    tile.type = GDT_UInt16;
    Add(Create("a.tif", tile, [](int, int) { return 65535.0; }));
    tile.col = 12;
    Add(Create("b.tif", tile));
    Merge();

    Raster raster = Read(m_output);
    EXPECT_EQ(raster.type, GDT_Int32);
    EXPECT_EQ(raster.At(0, 0), 65535);
    EXPECT_EQ(raster.At(11, 0), -9999);
}

TEST_F(vrDEMOperationsTest, DifferentFormats) {
    Tile tile;
    tile.epsg = 0;
    Add(Create("a.tif", tile));
    Add(CreateASCII());
    Merge();

    Raster raster = Read(m_output);
    ASSERT_EQ(raster.width, 13);
    ASSERT_EQ(raster.height, 8);
    EXPECT_EQ(raster.epsg, 0);
    EXPECT_EQ(raster.At(9, 0), Elevation(9, 0));
    EXPECT_EQ(raster.At(10, 0), 510.5);
    EXPECT_EQ(raster.At(11, 1), -9999);
    EXPECT_EQ(raster.At(12, 1), 612.5);
    EXPECT_EQ(raster.At(12, 7), -9999);
}

TEST_F(vrDEMOperationsTest, NonAsciiFileNames) {
    m_output = wxFileName(m_dir, wxString::FromUTF8("r\xC3\xA9sultat.tif"));
    Tile tile;
    Add(Create(wxString::FromUTF8("vall\xC3\xA9"
                                  "e 1.tif"),
               tile));
    tile.col = 10;
    Add(Create(wxString::FromUTF8("vall\xC3\xA9"
                                  "e 2.tif"),
               tile));
    Merge();
    EXPECT_EQ(Read(m_output).width, 20);
}

TEST_F(vrDEMOperationsTest, ManyTiles) {
    // more files than what can be opened at the same time by default on macOS (256)
    Tile tile;
    tile.width = 2;
    tile.height = 2;
    for (int i = 0; i < 300; i++) {
        tile.col = i * 2;
        Add(Create(wxString::Format("tile%d.tif", i), tile));
    }
    Merge();

    Raster raster = Read(m_output);
    ASSERT_EQ(raster.width, 600);
    for (int col = 0; col < raster.width; col++) {
        ASSERT_EQ(raster.At(col, 1), Elevation(col, 1));
    }
}

TEST_F(vrDEMOperationsTest, ShiftedGridIsDetected) {
    Tile tile;
    Add(Create("a.tif", tile));
    tile.col = 10.4;
    Add(Create("b.tif", tile));
    EXPECT_FALSE(m_operations.IsGridAligned());
    Merge();
    EXPECT_EQ(Read(m_output).width, 20);
}

// ---- single file ----

TEST_F(vrDEMOperationsTest, SingleGeoTIFFIsCopied) {
    wxFileName source(g_TestPath, g_TestFileMNT);
    Add(source);
    Merge();

    Raster expected = Read(source);
    Raster raster = Read(m_output);
    EXPECT_EQ(raster.width, expected.width);
    EXPECT_EQ(raster.height, expected.height);
    EXPECT_EQ(raster.type, expected.type);
    EXPECT_EQ(raster.gt, expected.gt);
    EXPECT_EQ(raster.has_nodata, expected.has_nodata);
    EXPECT_EQ(raster.nodata, expected.nodata);
    EXPECT_TRUE(raster.data == expected.data);
    EXPECT_EQ(raster.epsg, expected.epsg);
    // same resolution and coordinate system: accepted with the source
    Add(m_output);
}

TEST_F(vrDEMOperationsTest, SingleFileIsConvertedToGeoTIFF) {
    Add(CreateASCII());
    Merge();

    Raster raster = Read(m_output);  // fails if it isn't a GeoTIFF
    ASSERT_EQ(raster.width, 3);
    ASSERT_EQ(raster.height, 2);
    EXPECT_EQ(raster.nodata, -9999);
    EXPECT_EQ(raster.data, (std::vector<double>{510.5, 511.5, 512.5, 610.5, -9999, 612.5}));
}

// ---- rejected input files ----

TEST_F(vrDEMOperationsTest, RejectUnsupportedFiles) {
    ExpectRejected(wxFileName(m_dir, "missing.tif"), "isn't supported by GDAL");
    ExpectRejected(WriteText("text.tif", "this is not a raster"), "isn't supported by GDAL");
    ExpectRejected(wxFileName(g_TestPath, g_TestFileSHP), "isn't supported by GDAL");
}

TEST_F(vrDEMOperationsTest, RejectFilesWhichAreNotDEM) {
    Tile tile;
    tile.bands = 3;
    ExpectRejected(Create("rgb.tif", tile), "3 bands");

    tile = Tile();
    tile.type = GDT_CFloat32;
    ExpectRejected(Create("complex.tif", tile), "CFloat32");

    tile = Tile();
    tile.type = GDT_Byte;
    tile.color_table = true;
    ExpectRejected(Create("palette.tif", tile, [](int, int) { return 0.0; }), "colour table");

    tile = Tile();
    tile.georeferenced = false;
    tile.epsg = 0;
    ExpectRejected(Create("nogeo.tif", tile), "isn't georeferenced");

    tile = Tile();
    tile.rotation = 0.5;
    ExpectRejected(Create("rotated.tif", tile), "north-up");
}

TEST_F(vrDEMOperationsTest, RejectDifferentResolution) {
    Tile tile;
    Add(Create("a.tif", tile));
    tile.resolution = 2.5;
    ExpectRejected(Create("b.tif", tile), "resolution is different: 2.5 x 2.5 instead of 2 x 2");

    // compatible files can still be added and merged after an error
    tile.resolution = 2.0;
    tile.col = 10;
    Add(Create("c.tif", tile));
    Merge();
    EXPECT_EQ(Read(m_output).width, 20);
}

TEST_F(vrDEMOperationsTest, RoundedResolutionIsAccepted) {
    Tile tile;
    Add(Create("a.tif", tile));
    tile.resolution = 2.0000000001;
    Add(Create("b.tif", tile));
}

TEST_F(vrDEMOperationsTest, RejectDifferentCoordinateSystem) {
    Tile tile;
    Add(Create("a.tif", tile));
    tile.epsg = 21781;
    ExpectRejected(Create("b.tif", tile), "coordinate system is different");
    tile.epsg = 0;
    ExpectRejected(Create("c.tif", tile), "coordinate system is different: none");
}

TEST_F(vrDEMOperationsTest, RejectDuplicate) {
    wxFileName file = Create("a.tif", Tile());
    Add(file);
    ExpectRejected(file, "already in the list");
}

TEST_F(vrDEMOperationsTest, ClearForgetsReference) {
    Tile tile;
    Add(Create("a.tif", tile));
    m_operations.Clear();
    EXPECT_EQ(m_operations.GetCount(), 0u);
    tile.resolution = 5;
    tile.epsg = 21781;
    Add(Create("b.tif", tile));
}

// ---- merge errors ----

TEST_F(vrDEMOperationsTest, MergeWithoutInputOrOutput) {
    EXPECT_FALSE(m_operations.Merge(m_output));
    EXPECT_FALSE(m_output.FileExists());
    Add(Create("a.tif", Tile()));
    EXPECT_FALSE(m_operations.Merge(wxFileName()));
    EXPECT_FALSE(m_operations.GetLastError().IsEmpty());
}

TEST_F(vrDEMOperationsTest, OutputCannotBeAnInput) {
    wxFileName file = Create("a.tif", Tile());
    Add(file);
    EXPECT_FALSE(m_operations.Merge(file));
    EXPECT_EQ(Read(file).At(3, 3), Elevation(3, 3));
}

TEST_F(vrDEMOperationsTest, OutputDirectoryDoesNotExist) {
    Add(Create("a.tif", Tile()));
    EXPECT_FALSE(m_operations.Merge(wxFileName(m_dir + "/missing", "merged.tif")));
    EXPECT_FALSE(m_operations.GetLastError().IsEmpty());
}

TEST_F(vrDEMOperationsTest, ExistingOutputIsReplaced) {
    m_output = WriteText("merged.tif", "dummy");
    WriteText("merged.tif.aux.xml", "<PAMDataset></PAMDataset>");
    Tile tile;
    Add(Create("a.tif", tile));
    tile.col = 10;
    Add(Create("b.tif", tile));
    Merge();
    EXPECT_EQ(Read(m_output).width, 20);
    EXPECT_EQ(CountFiles(), 3u);
}

TEST_F(vrDEMOperationsTest, ErrorsKeepExistingOutput) {
    m_output = WriteText("merged.tif", "dummy");
    Tile tile;
    Add(Create("a.tif", tile));
    tile.col = 10;
    wxFileName removed = Create("b.tif", tile);
    Add(removed);

    EXPECT_FALSE(m_operations.Merge(m_output, StopProgress));
    EXPECT_TRUE(m_operations.GetLastError().Contains("Cancelled")) << m_operations.GetLastError();
    EXPECT_EQ(m_output.GetSize(), 5u);
    EXPECT_EQ(CountFiles(), 3u);

    // a file removed after it was added must not be silently skipped
    ASSERT_TRUE(wxRemoveFile(removed.GetFullPath()));
    EXPECT_FALSE(m_operations.Merge(m_output));
    EXPECT_TRUE(m_operations.GetLastError().Contains("b.tif")) << m_operations.GetLastError();
    EXPECT_EQ(m_output.GetSize(), 5u);
    EXPECT_EQ(CountFiles(), 2u);
}

// ---- hillshade ----

namespace {

using HillshadeOptions = vrDEMOperations::HillshadeOptions;

// 45 degrees slope facing west (pixels of 2 m)
double WestSlope(int col, int) {
    return 500 + 2 * col;
}

double Flat(int, int) {
    return 500;
}

}  // namespace

TEST_F(vrDEMOperationsTest, HillshadeKeepsGeoreferencing) {
    wxFileName file = Create("a.tif", Tile(), Flat);
    HillshadeOptions options;
    options.altitude = 90;
    ASSERT_TRUE(m_operations.Hillshade(file, m_output, options)) << m_operations.GetLastError();

    Raster raster = Read(m_output);
    ASSERT_EQ(raster.width, 10);
    ASSERT_EQ(raster.height, 8);
    EXPECT_EQ(raster.type, GDT_Byte);
    EXPECT_EQ(raster.epsg, 2056);
    EXPECT_EQ(raster.gt[0], kOriginX);
    EXPECT_EQ(raster.gt[5], -2.0);
    EXPECT_EQ(raster.nodata, 0);
    // flat area lit vertically: white everywhere, borders included
    EXPECT_EQ(raster.data, std::vector<double>(80, 255.0));
    EXPECT_EQ(CountFiles(), 2u);
}

TEST_F(vrDEMOperationsTest, HillshadeLightDirection) {
    wxFileName file = Create("a.tif", Tile(), WestSlope);
    HillshadeOptions options;
    options.azimuth = 270;
    ASSERT_TRUE(m_operations.Hillshade(file, m_output, options)) << m_operations.GetLastError();
    EXPECT_EQ(Read(m_output).At(5, 4), 255);  // perpendicular to the light

    options.azimuth = 90;
    options.altitude = 30;
    ASSERT_TRUE(m_operations.Hillshade(file, m_output, options)) << m_operations.GetLastError();
    EXPECT_EQ(Read(m_output).At(5, 4), 1);  // in the shadow, but not nodata

    // lit vertically: 1 + 254 * cos(slope)
    options.altitude = 90;
    options.vertical_exaggeration = 3;
    ASSERT_TRUE(m_operations.Hillshade(file, m_output, options)) << m_operations.GetLastError();
    EXPECT_NEAR(Read(m_output).At(5, 4), 1 + 254 / std::sqrt(10.0), 1);
}

TEST_F(vrDEMOperationsTest, HillshadeModesAndAlgorithms) {
    wxFileName file(g_TestPath, g_TestFileMNT);
    std::vector<std::vector<double>> results;
    for (auto algorithm :
         {vrDEMOperations::GradientAlgorithm::Horn, vrDEMOperations::GradientAlgorithm::ZevenbergenThorne}) {
        for (auto mode : {vrDEMOperations::HillshadeMode::Standard, vrDEMOperations::HillshadeMode::Combined,
                          vrDEMOperations::HillshadeMode::Igor}) {
            HillshadeOptions options;
            options.algorithm = algorithm;
            options.mode = mode;
            ASSERT_TRUE(m_operations.Hillshade(file, m_output, options)) << m_operations.GetLastError();
            results.push_back(Read(m_output).data);
        }
    }
    // each option changes the result
    for (size_t i = 0; i < results.size(); i++) {
        for (size_t j = i + 1; j < results.size(); j++) {
            EXPECT_FALSE(results[i] == results[j]) << i << " " << j;
        }
    }
}

TEST_F(vrDEMOperationsTest, HillshadeNoData) {
    Tile tile;
    tile.has_nodata = true;
    wxFileName file = Create("a.tif", tile, [](int col, int row) { return col == 5 && row == 4 ? -9999.0 : 500.0; });
    ASSERT_TRUE(m_operations.Hillshade(file, m_output, HillshadeOptions())) << m_operations.GetLastError();
    Raster raster = Read(m_output);
    EXPECT_EQ(raster.At(5, 4), 0);
    EXPECT_EQ(raster.At(4, 4), raster.At(1, 1));  // the neighbours are computed
    EXPECT_GT(raster.At(1, 1), 0);
}

TEST_F(vrDEMOperationsTest, HillshadeErrorsKeepExistingOutput) {
    m_output = WriteText("merged.tif", "dummy");
    wxFileName file = Create("a.tif", Tile());
    HillshadeOptions options;

    EXPECT_FALSE(m_operations.Hillshade(file, m_output, options, StopProgress));
    EXPECT_TRUE(m_operations.GetLastError().Contains("Cancelled")) << m_operations.GetLastError();
    EXPECT_FALSE(m_operations.Hillshade(wxFileName(m_dir, "missing.tif"), m_output, options));
    EXPECT_FALSE(m_operations.GetLastError().IsEmpty());
    EXPECT_FALSE(m_operations.Hillshade(file, wxFileName(m_dir + "/missing", "out.tif"), options));
    EXPECT_FALSE(m_operations.GetLastError().IsEmpty());
    EXPECT_FALSE(m_operations.Hillshade(file, file, options));
    EXPECT_FALSE(m_operations.GetLastError().IsEmpty());

    EXPECT_EQ(m_output.GetSize(), 5u);
    EXPECT_EQ(Read(file).At(3, 3), Elevation(3, 3));
    EXPECT_EQ(CountFiles(), 2u);
}

TEST_F(vrDEMOperationsTest, HillshadeOfTruncatedFile) {
    Tile tile;
    tile.width = 200;
    tile.height = 200;
    wxFileName file = Create("a.tif", tile);
    wxFileName truncated(m_dir, "truncated.tif");
    {
        wxFFile source(file.GetFullPath(), "rb");
        std::vector<char> content(static_cast<size_t>(source.Length()) / 2);
        ASSERT_EQ(source.Read(content.data(), content.size()), content.size());
        wxFFile destination(truncated.GetFullPath(), "wb");
        ASSERT_EQ(destination.Write(content.data(), content.size()), content.size());
    }
    // the first lines are computed before the error: an incomplete hillshade must not be kept
    EXPECT_FALSE(m_operations.Hillshade(truncated, m_output, HillshadeOptions()));
    EXPECT_TRUE(m_operations.GetLastError().Contains("Unable to create")) << m_operations.GetLastError();
    EXPECT_FALSE(m_output.FileExists());
    EXPECT_EQ(CountFiles(), 2u);
}
