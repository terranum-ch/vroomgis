// Tests for reprojecting rasters (vrReprojection).

#include <gtest/gtest.h>

#include <cmath>
#include <functional>
#include <thread>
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
#include "vrreprojection.h"

namespace {

constexpr double kPixel = 1.0 / 3600;  // 1 arc second
constexpr double kLon = 7.4;
constexpr double kLat = 46.3;

struct Source {
    int size = 100;
    int bands = 1;
    int epsg = 4326;  // 0: no coordinate system
    GDALDataType type = GDT_Float32;
    double lon = kLon;
    bool georeferenced = true;
    bool color_table = false;
    bool has_nodata = false;
    double nodata = 0;
};

double Flat(int, int) {
    return 500;
}

double Slope(int col, int row) {
    return 500 + col + 2 * row;
}

int StopProgress(double, const char*, void*) {
    return FALSE;
}

int CheckThread(double, const char*, void* data) {
    auto* calls = static_cast<std::vector<std::thread::id>*>(data);
    calls->push_back(std::this_thread::get_id());
    return TRUE;
}

}  // namespace

class vrReprojectionTest : public ::testing::Test {
  public:
    wxString m_dir = GetTestOutputDir();
    wxFileName m_output = wxFileName(m_dir, "output.tif");
    vrReprojection m_reprojection;
    vrReprojection::Options m_options;

    void SetUp() override {
        GDALAllRegister();
        if (wxDirExists(m_dir)) {
            ASSERT_TRUE(wxFileName::Rmdir(m_dir, wxPATH_RMDIR_RECURSIVE));
        }
        ASSERT_TRUE(wxFileName::Mkdir(m_dir));
        ASSERT_TRUE(vrReprojection::ParseEPSG("2056", m_options.dst_srs));
    }

    wxFileName Create(const Source& source, const std::function<double(int, int)>& value = Flat) {
        wxFileName file(m_dir, "input.tif");
        GDALDatasetUniquePtr dataset(GetGDALDriverManager()->GetDriverByName("GTiff")->Create(
            file.GetFullPath().utf8_str(), source.size, source.size, source.bands, source.type, nullptr));
        EXPECT_TRUE(dataset);
        if (source.georeferenced) {
            double gt[6] = {source.lon, kPixel, 0, kLat, 0, -kPixel};
            dataset->SetGeoTransform(gt);
        }
        if (source.epsg != 0) {
            OGRSpatialReference srs;
            EXPECT_EQ(srs.importFromEPSG(source.epsg), OGRERR_NONE);
            dataset->SetSpatialRef(&srs);
        }
        std::vector<double> data;
        for (int y = 0; y < source.size; y++) {
            for (int x = 0; x < source.size; x++) {
                data.push_back(value(x, y));
            }
        }
        for (int b = 1; b <= source.bands; b++) {
            GDALRasterBand* band = dataset->GetRasterBand(b);
            if (source.color_table) {
                GDALColorTable table;
                GDALColorEntry entry = {255, 0, 0, 255};
                table.SetColorEntry(0, &entry);
                band->SetColorTable(&table);
            }
            if (source.has_nodata) {
                band->SetNoDataValue(source.nodata);
            }
            EXPECT_EQ(band->RasterIO(GF_Write, 0, 0, source.size, source.size, data.data(), source.size, source.size,
                                     GDT_Float64, 0, 0, nullptr),
                      CE_None);
        }
        return file;
    }

    GDALDatasetUniquePtr Reproject(const wxFileName& input) {
        EXPECT_TRUE(m_reprojection.Reproject(input, m_output, m_options)) << m_reprojection.GetLastError();
        GDALDatasetUniquePtr dataset(GDALDataset::Open(m_output.GetFullPath().utf8_str(), GDAL_OF_RASTER));
        EXPECT_TRUE(dataset);
        return dataset;
    }

    static std::vector<double> ReadBand(GDALDataset* dataset, int band = 1) {
        const int width = dataset->GetRasterXSize();
        const int height = dataset->GetRasterYSize();
        std::vector<double> data(static_cast<size_t>(width) * height);
        EXPECT_EQ(dataset->GetRasterBand(band)->RasterIO(GF_Read, 0, 0, width, height, data.data(), width, height,
                                                         GDT_Float64, 0, 0, nullptr),
                  CE_None);
        return data;
    }

    size_t CountFiles() {
        wxArrayString files;
        return wxDir::GetAllFiles(m_dir, &files);
    }
};

TEST_F(vrReprojectionTest, ParseEPSG) {
    OGRSpatialReference srs;
    EXPECT_TRUE(vrReprojection::ParseEPSG(" epsg:2056 ", srs));
    EXPECT_EQ(vrReprojection::GetSRSName(srs), "CH1903+ / LV95");
    EXPECT_EQ(vrReprojection::GetSRSUnit(srs), "metre");
    EXPECT_TRUE(vrReprojection::ParseEPSG("4326", srs));
    EXPECT_EQ(vrReprojection::GetSRSUnit(srs), "degree");
    // unknown code, vertical and geocentric systems
    for (const char* text : {"", "abc", "-1", "999998", "5728", "4978"}) {
        EXPECT_FALSE(vrReprojection::ParseEPSG(text, srs)) << text;
    }
    EXPECT_TRUE(srs.IsGeographic());  // not modified by an error
}

TEST_F(vrReprojectionTest, DEMFromWGS84) {
    const wxFileName input = Create(Source());
    vrReprojection::OutputInfo info;
    ASSERT_TRUE(m_reprojection.GetOutputInfo(input, m_options, info)) << m_reprojection.GetLastError();

    GDALDatasetUniquePtr dataset = Reproject(input);
    ASSERT_TRUE(dataset);
    EXPECT_STREQ(dataset->GetSpatialRef()->GetAuthorityCode(nullptr), "2056");
    GDALGeoTransform gt;
    ASSERT_EQ(dataset->GetGeoTransform(gt), CE_None);
    // 1 arc second at this latitude is 21 x 31 m
    EXPECT_GT(gt[1], 21);
    EXPECT_LT(gt[1], 31);
    EXPECT_EQ(gt[1], -gt[5]);
    // the upper left corner is near Bern's meridian, 72 km south of the origin of the projection
    EXPECT_NEAR(gt[0], 2597000, 1000);
    EXPECT_NEAR(gt[3], 1127800, 1000);
    // the size announced before the reprojection is the real one
    EXPECT_EQ(info.width, dataset->GetRasterXSize());
    EXPECT_EQ(info.height, dataset->GetRasterYSize());
    EXPECT_EQ(info.pixel_width, gt[1]);

    // borders are nodata, elevations aren't modified
    EXPECT_EQ(dataset->GetRasterBand(1)->GetNoDataValue(), -9999);
    size_t valid = 0;
    for (double value : ReadBand(dataset.get())) {
        if (value != -9999) {
            ASSERT_NEAR(value, 500, 0.01);
            valid++;
        }
    }
    EXPECT_GT(valid, 5000u);
    EXPECT_EQ(CountFiles(), 2u);
}

// The C2D driver advises to use the reprojection for rotated DEMs, even if their projection is the right one
TEST_F(vrReprojectionTest, RotatedDEMBecomesNorthUp) {
    Source source;
    source.epsg = 2056;
    const wxFileName input = Create(source);
    {
        GDALDatasetUniquePtr dataset(
            GDALDataset::Open(input.GetFullPath().utf8_str(), GDAL_OF_RASTER | GDAL_OF_UPDATE));
        ASSERT_TRUE(dataset);
        double gt[6] = {2600000, 9, 3, 1200000, 3, -9};
        ASSERT_EQ(dataset->SetGeoTransform(gt), CE_None);
    }
    GDALDatasetUniquePtr dataset = Reproject(input);
    ASSERT_TRUE(dataset);
    GDALGeoTransform gt;
    ASSERT_EQ(dataset->GetGeoTransform(gt), CE_None);
    EXPECT_EQ(gt[2], 0);
    EXPECT_EQ(gt[4], 0);
    EXPECT_GT(gt[1], 0);
    EXPECT_LT(gt[5], 0);
}

TEST_F(vrReprojectionTest, Resolution) {
    m_options.resolution = 50;
    GDALDatasetUniquePtr dataset = Reproject(Create(Source()));
    ASSERT_TRUE(dataset);
    GDALGeoTransform gt;
    ASSERT_EQ(dataset->GetGeoTransform(gt), CE_None);
    EXPECT_EQ(gt[1], 50);
    EXPECT_EQ(gt[5], -50);
}

// Integer elevations (SRTM...) must not be rounded once interpolated
TEST_F(vrReprojectionTest, IntegerDEM) {
    Source source;
    source.type = GDT_Int16;
    source.has_nodata = true;
    source.nodata = -32768;
    const wxFileName input = Create(source, Slope);
    {
        GDALDatasetUniquePtr dataset = Reproject(input);
        ASSERT_TRUE(dataset);
        EXPECT_EQ(dataset->GetRasterBand(1)->GetRasterDataType(), GDT_Float32);
        EXPECT_EQ(dataset->GetRasterBand(1)->GetNoDataValue(), -32768);
        size_t decimals = 0;
        for (double value : ReadBand(dataset.get())) {
            decimals += value != std::round(value) ? 1 : 0;
        }
        EXPECT_GT(decimals, 1000u);
    }
    m_options.resampling = vrReprojection::Resampling::Nearest;
    GDALDatasetUniquePtr dataset = Reproject(input);
    ASSERT_TRUE(dataset);
    EXPECT_EQ(dataset->GetRasterBand(1)->GetRasterDataType(), GDT_Int16);
}

TEST_F(vrReprojectionTest, ImageHasTransparentBorders) {
    Source source;
    source.bands = 3;
    source.lon = 6.5;
    source.type = GDT_Byte;
    GDALDatasetUniquePtr dataset = Reproject(Create(source, [](int, int) { return 200; }));
    ASSERT_TRUE(dataset);
    ASSERT_EQ(dataset->GetRasterCount(), 4);
    EXPECT_EQ(dataset->GetRasterBand(4)->GetColorInterpretation(), GCI_AlphaBand);
    const std::vector<double> alpha = ReadBand(dataset.get(), 4);
    // at 0.9 degree from the central meridian, the image is rotated: its corners are empty
    EXPECT_EQ(alpha.front(), 0);
    EXPECT_EQ(alpha.back(), 0);
    const size_t width = dataset->GetRasterXSize();
    const size_t height = dataset->GetRasterYSize();
    EXPECT_EQ(alpha[height / 2 * width + width / 2], 255);
}

TEST_F(vrReprojectionTest, ColorTableIsNotInterpolated) {
    Source source;
    source.type = GDT_Byte;
    source.color_table = true;
    GDALDatasetUniquePtr dataset = Reproject(Create(source, [](int col, int) { return col % 2 == 0 ? 10 : 200; }));
    ASSERT_TRUE(dataset);
    EXPECT_EQ(dataset->GetRasterCount(), 1);
    EXPECT_NE(dataset->GetRasterBand(1)->GetColorTable(), nullptr);
    for (double value : ReadBand(dataset.get())) {
        ASSERT_TRUE(value == 0 || value == 10 || value == 200) << value;
    }
}

TEST_F(vrReprojectionTest, MissingSourceProjection) {
    Source source;
    source.epsg = 0;
    const wxFileName input = Create(source);
    vrReprojection::RasterInfo info;
    ASSERT_TRUE(m_reprojection.ReadInfo(input, info));
    EXPECT_TRUE(info.srs.IsEmpty());
    EXPECT_FALSE(m_reprojection.Reproject(input, m_output, m_options));
    EXPECT_TRUE(m_reprojection.GetLastError().Contains("no projection")) << m_reprojection.GetLastError();

    ASSERT_TRUE(vrReprojection::ParseEPSG("4326", m_options.src_srs));
    GDALDatasetUniquePtr dataset = Reproject(input);
    ASSERT_TRUE(dataset);
    GDALGeoTransform gt;
    ASSERT_EQ(dataset->GetGeoTransform(gt), CE_None);
    EXPECT_NEAR(gt[0], 2597000, 1000);
}

TEST_F(vrReprojectionTest, RejectedFiles) {
    vrReprojection::RasterInfo info;
    EXPECT_FALSE(m_reprojection.ReadInfo(wxFileName(m_dir, "missing.tif"), info));
    EXPECT_FALSE(m_reprojection.GetLastError().IsEmpty());

    Source source;
    source.epsg = 0;
    source.georeferenced = false;
    EXPECT_FALSE(m_reprojection.ReadInfo(Create(source), info));
    EXPECT_TRUE(m_reprojection.GetLastError().Contains("georeferenced")) << m_reprojection.GetLastError();
}

// The C2D driver isn't part of GDAL: files are recognised by their metadata, or by their extension
TEST_F(vrReprojectionTest, RejectedC2D) {
    vrReprojection::RasterInfo info;
    const wxFileName input = Create(Source());
    ASSERT_TRUE(m_reprojection.ReadInfo(input, info)) << m_reprojection.GetLastError();

    const wxFileName c2d(m_dir, "coltop.c2d");
    ASSERT_TRUE(wxCopyFile(input.GetFullPath(), c2d.GetFullPath()));
    EXPECT_FALSE(m_reprojection.ReadInfo(c2d, info));
    EXPECT_TRUE(m_reprojection.GetLastError().Contains("Coltop")) << m_reprojection.GetLastError();

    {
        GDALDatasetUniquePtr dataset(
            GDALDataset::Open(input.GetFullPath().utf8_str(), GDAL_OF_RASTER | GDAL_OF_UPDATE));
        ASSERT_TRUE(dataset);
        ASSERT_EQ(dataset->SetMetadataItem("C2D_ALGORITHM", "test"), CE_None);
    }
    EXPECT_FALSE(m_reprojection.ReadInfo(input, info));
    EXPECT_TRUE(m_reprojection.GetLastError().Contains("Coltop")) << m_reprojection.GetLastError();
}

TEST_F(vrReprojectionTest, ErrorsKeepExistingOutput) {
    {
        wxFFile stream(m_output.GetFullPath(), "w");
        ASSERT_TRUE(stream.Write("dummy"));
    }
    const wxFileName input = Create(Source());
    EXPECT_FALSE(m_reprojection.Reproject(input, m_output, m_options, StopProgress));
    EXPECT_TRUE(m_reprojection.GetLastError().Contains("Cancelled")) << m_reprojection.GetLastError();
    EXPECT_FALSE(m_reprojection.Reproject(input, input, m_options));
    EXPECT_FALSE(m_reprojection.Reproject(input, wxFileName(m_dir + "/missing", "out.tif"), m_options));
    EXPECT_FALSE(m_reprojection.GetLastError().IsEmpty());

    // incomplete file
    wxFileName truncated(m_dir, "truncated.tif");
    {
        wxFFile source(input.GetFullPath(), "rb");
        std::vector<char> content(static_cast<size_t>(source.Length()) / 2);
        ASSERT_EQ(source.Read(content.data(), content.size()), content.size());
        wxFFile destination(truncated.GetFullPath(), "wb");
        ASSERT_EQ(destination.Write(content.data(), content.size()), content.size());
    }
    EXPECT_FALSE(m_reprojection.Reproject(truncated, m_output, m_options));

    EXPECT_EQ(m_output.GetSize(), 5u);
    EXPECT_EQ(CountFiles(), 3u);
}

// The progress function updates a window: it must be called from the main thread
TEST_F(vrReprojectionTest, ProgressThread) {
    Source source;
    source.size = 1000;
    std::vector<std::thread::id> calls;
    ASSERT_TRUE(m_reprojection.Reproject(Create(source), m_output, m_options, CheckThread, &calls))
        << m_reprojection.GetLastError();
    EXPECT_GT(calls.size(), 2u);
    for (const auto& id : calls) {
        ASSERT_EQ(id, std::this_thread::get_id());
    }
}
