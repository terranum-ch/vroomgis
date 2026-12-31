// Tests for the description of the layers (vrLayerInfo) and its dialog.

#include <gtest/gtest.h>

#include <map>

#include "test_param.h"
// clang-format off
#include "dialogs/vrlayerinfo_dlg.h"
#include "vrlayerinfo.h"
#include "vrlayerraster.h"
#include "vrlayervector.h"
#include "vrlayervectorc2p.h"
// clang-format on

class vrLayerInfoTest : public ::testing::Test {
  public:
    void SetUp() override {
        GDALAllRegister();
    }

    static std::map<wxString, wxString> GetMap(const vrLayerInfo& info) {
        std::map<wxString, wxString> result;
        for (const auto& item : info.GetItems()) {
            result[item.first] = item.second;
        }
        return result;
    }
};

TEST_F(vrLayerInfoTest, Raster) {
    const wxFileName file(g_TestPath, g_TestFileMNT);
    vrLayerRasterGDAL layer;
    ASSERT_TRUE(layer.Open(file));
    auto info = vrLayerInfo::Create(&layer);
    auto* raster = dynamic_cast<vrLayerInfoRaster*>(info.get());
    ASSERT_NE(raster, nullptr);
    EXPECT_EQ(raster->width, 500);
    EXPECT_EQ(raster->height, 1000);
    EXPECT_EQ(raster->type, GDT_Float32);
    EXPECT_TRUE(raster->IsDEM());

    vrRealRect rect;
    ASSERT_TRUE(layer.GetExtent(rect));
    ASSERT_TRUE(raster->extent.IsInit());
    EXPECT_NEAR(raster->extent.MinX, rect.GetLeft(), 1e-6);
    EXPECT_NEAR(raster->extent.MaxX, rect.GetRight(), 1e-6);

    auto items = GetMap(*info);
    EXPECT_EQ(items["Name"], g_TestFileMNT);
    EXPECT_EQ(items["File"], file.GetFullPath());
    EXPECT_EQ(items["Format"], "GeoTIFF");
    EXPECT_EQ(items["Size"], "500 x 1000 pixels");
    EXPECT_EQ(items["Data type"], "Float32");
}

TEST_F(vrLayerInfoTest, RasterRotatedOrNotGeoreferenced) {
    GDALDatasetUniquePtr dataset(
        GetGDALDriverManager()->GetDriverByName("MEM")->Create("", 10, 20, 1, GDT_Byte, nullptr));
    vrLayerInfoRaster plain;
    plain.Read(dataset.get());
    EXPECT_FALSE(plain.georeferenced);
    EXPECT_FALSE(plain.extent.IsInit());
    auto items = GetMap(plain);
    EXPECT_EQ(items["Georeferencing"], "none");
    EXPECT_EQ(items["Coordinate system"], "none");
    EXPECT_EQ(items.count("Extent X"), 0u);

    double gt[6] = {100, 4, 3, 200, 3, -4};
    ASSERT_EQ(dataset->SetGeoTransform(gt), CE_None);
    vrLayerInfoRaster rotated;
    rotated.Read(dataset.get());
    EXPECT_DOUBLE_EQ(rotated.pixel_width, 5);
    EXPECT_DOUBLE_EQ(rotated.pixel_height, 5);
    EXPECT_DOUBLE_EQ(rotated.extent.MinX, 100);
    EXPECT_DOUBLE_EQ(rotated.extent.MaxX, 200);
    EXPECT_DOUBLE_EQ(rotated.extent.MinY, 120);
    EXPECT_DOUBLE_EQ(rotated.extent.MaxY, 230);
}

// The description must not depend on the displayed area, nor modify it
TEST_F(vrLayerInfoTest, VectorKeepsSpatialFilter) {
    vrLayerVectorOGR layer;
    ASSERT_TRUE(layer.Open(wxFileName(g_TestPath, g_TestFileSHP2)));
    const long count = layer.GetFeatureCount(false);
    ASSERT_GT(count, 1);
    layer.GetLayerRef()->SetSpatialFilterRect(0, 0, 1, 1);
    ASSERT_EQ(layer.GetFeatureCount(true), 0);

    auto info = vrLayerInfo::Create(&layer);
    auto* vector = dynamic_cast<vrLayerInfoVector*>(info.get());
    ASSERT_NE(vector, nullptr);
    EXPECT_EQ(vector->feature_count, count);
    EXPECT_EQ(wkbFlatten(vector->geometry_type), wkbLineString);
    EXPECT_FALSE(vector->fields.IsEmpty());
    EXPECT_TRUE(vector->extent.IsInit());
    EXPECT_EQ(layer.GetFeatureCount(true), 0);
}

TEST_F(vrLayerInfoTest, VectorInMemory) {
    vrLayerVectorOGR layer;
    ASSERT_TRUE(layer.Create(wxFileName("", "profile", "memory"), wkbLineString));
    auto items = GetMap(*vrLayerInfo::Create(&layer));
    EXPECT_EQ(items["Name"], "profile");
    EXPECT_EQ(items["Geometry"], "Line");
    EXPECT_EQ(items["Features"], "0");
    EXPECT_EQ(items["Attributes"], "0");
    EXPECT_EQ(items.count("File"), 0u);
    EXPECT_EQ(items.count("Extent X"), 0u);  // not the default extent of vrLayerVectorOGR::GetExtent()
}

TEST_F(vrLayerInfoTest, GeometryNames) {
    EXPECT_EQ(vrLayerInfoVector::GetGeometryName(wkbPoint), "Point");
    EXPECT_EQ(vrLayerInfoVector::GetGeometryName(wkbPolygon25D), "Polygon (3D)");
    EXPECT_EQ(vrLayerInfoVector::GetGeometryName(wkbUnknown), "unknown");
}

// Dips without position are stored at (NoData, NoData)
TEST_F(vrLayerInfoTest, C2PDips) {
    const wxFileName file(GetTestOutputDir(), "project.c2p");
    if (file.FileExists()) {
        ASSERT_TRUE(wxRemoveFile(file.GetFullPath()));
    }
    const double nodata = vrLayerVectorC2P().GetNoDataValue();
    auto add_point = [](OGRLayer* layer, double x, double y) {
        OGRFeatureUniquePtr feature(OGRFeature::CreateFeature(layer->GetLayerDefn()));
        OGRPoint point(x, y);
        feature->SetGeometry(&point);
        EXPECT_EQ(layer->CreateFeature(feature.get()), OGRERR_NONE);
    };
    {
        GDALDatasetUniquePtr dataset(GetGDALDriverManager()->GetDriverByName("SQLite")->Create(
            file.GetFullPath().utf8_str(), 0, 0, 0, GDT_Unknown, nullptr));
        ASSERT_TRUE(dataset);
        const char* const options[] = {"LAUNDER=NO", nullptr};
        OGRLayer* dips = dataset->CreateLayer("CT_DIP", nullptr, wkbPoint, const_cast<char**>(options));
        ASSERT_NE(dips, nullptr);
        add_point(dips, nodata, nodata);
    }
    {
        vrLayerVectorC2P layer;
        ASSERT_TRUE(layer.Open(file));
        auto items = GetMap(*vrLayerInfo::Create(&layer));
        EXPECT_EQ(items["Features"], "1");
        EXPECT_EQ(items.count("Extent X"), 0u);
        EXPECT_EQ(items.count("File"), 0u);
        vrRealRect rect;
        ASSERT_TRUE(layer.GetExtent(rect));
        EXPECT_EQ(rect.GetRight(), 1000);  // default extent
        add_point(layer.GetLayerRef(), 10, 20);
        add_point(layer.GetLayerRef(), 30, 50);
        items = GetMap(*vrLayerInfo::Create(&layer));
        EXPECT_EQ(items["Extent X"], "10.00 ; 30.00");
        ASSERT_TRUE(layer.GetExtent(rect));
        EXPECT_EQ(rect.GetRight(), 30);
    }
}

TEST_F(vrLayerInfoTest, Dialog) {
    vrLayerRasterGDAL layer;
    ASSERT_TRUE(layer.Open(wxFileName(g_TestPath, g_TestFileMNT)));
    auto info = vrLayerInfo::Create(&layer);
    vrLayerInfoDlg dialog(nullptr, *info);
    EXPECT_EQ(static_cast<size_t>(dialog.m_ctrl_list->GetItemCount()), info->GetItems().size());
    EXPECT_TRUE(dialog.GetText().Contains("Size\t500 x 1000 pixels\n"));
}
