/***************************************************************************
 test_vrlayervectorGDAL.h
 Test the GDAL Layers
 -------------------
 copyright            : (C) 2009 CREALP Lucien Schreiber
 email                : lucien.schreiber at crealp dot vs dot ch
 ***************************************************************************/

/***************************************************************************
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 ***************************************************************************/

#include <gtest/gtest.h>

#include <limits>

#include "test_param.h"  //for test parameters
#include "vrlayer.h"
#include "vrlayermanager.h"
#include "vrlayerraster.h"
#include "vrlayervector.h"

class LayerRasterGDAL : public ::testing::Test {
    friend class vrLayerRasterGDAL;
    void SetUp() override {
        GDALAllRegister();
        OGRRegisterAll();
    }
};

TEST_F(LayerRasterGDAL, OpenLayerRasterGDAL) {
    // init lib.
    vrLayerManager myManager;

    vrLayerRasterGDAL myLayer;
    EXPECT_FALSE(myLayer.IsOK());
    EXPECT_EQ(myLayer.Open(wxFileName(g_TestPath, g_TestFileMNT), true), true);
    EXPECT_EQ(myLayer.GetType(), vrDRIVER_RASTER_TIFF);
    EXPECT_TRUE(myLayer.IsOK());
    EXPECT_EQ(myLayer.Open(wxFileName(g_TestPath, g_TestFileMNT), true), true);
}

TEST_F(LayerRasterGDAL, GetExtentRasterGDAL) {
    wxLogMessage("Testing getting extent for GDAL extent");
    vrRealRect myExtent;
    EXPECT_TRUE(myExtent.IsEmpty());

    // extent failed, layer not opened
    vrLayerRasterGDAL myLayer;
    EXPECT_FALSE(myLayer.GetExtent(myExtent));

    // extent ok for layer GDAL
    EXPECT_EQ(myLayer.Open(wxFileName(g_TestPath, g_TestFileMNT), false), true);
    EXPECT_EQ(myLayer.IsOK(), true);
    EXPECT_TRUE(myLayer.GetExtent(myExtent));
    EXPECT_EQ((int)myExtent.GetLeft(), 597999);
    EXPECT_EQ((int)myExtent.GetTop(), 116001);
    EXPECT_EQ((int)myExtent.GetRight(), 598999);
    EXPECT_EQ((int)myExtent.GetBottom(), 114001);
}

TEST_F(LayerRasterGDAL, GettingExtentGDAL2) {
    // GETTING EXTENT FOR ROTATED RASTERS RETURN MAX EXTENT
    vrRealRect myExtent;
    EXPECT_TRUE(myExtent.IsEmpty());

    // extent failed, layer not opened
    vrLayerRasterGDAL myLayer;
    EXPECT_FALSE(myLayer.GetExtent(myExtent));

    // extent ok for layer GDAL
    EXPECT_EQ(myLayer.Open(wxFileName(g_TestPath, g_TestFileJPEG), false), true);
    EXPECT_EQ(myLayer.IsOK(), true);
    EXPECT_TRUE(myLayer.GetExtent(myExtent));
    EXPECT_DOUBLE_EQ(myExtent.GetLeft(), 598000.0);
    EXPECT_DOUBLE_EQ(myExtent.GetTop(), 116000.0);
    EXPECT_DOUBLE_EQ(myExtent.GetRight(), 599000.0);
    EXPECT_DOUBLE_EQ(myExtent.GetBottom(), 114000.0);

    wxLogMessage("Windows extent is :\nleft : \t%.3f\nright : \t%.3f\ntop : \t%.3f\nbottom : \t%.3f",
                 myExtent.GetLeft(), myExtent.GetRight(), myExtent.GetTop(), myExtent.GetBottom());
}

TEST_F(LayerRasterGDAL, GetPixelValueGDAL) {
    wxLogMessage("Testing getting pixel value for GDAL raster");
    vrRealRect myExtent;
    EXPECT_TRUE(myExtent.IsEmpty());

    // extent failed, layer not opened
    vrLayerRasterGDAL myLayer;
    EXPECT_FALSE(myLayer.GetExtent(myExtent));

    // extent ok for layer GDAL
    EXPECT_EQ(myLayer.Open(wxFileName(g_TestPath, g_TestFileMNT), false), true);
    EXPECT_EQ(myLayer.IsOK(), true);
    wxArrayDouble myValues;
    EXPECT_TRUE(myLayer.GetPixelValue(598100, 115000, myValues));
    EXPECT_TRUE(myValues.GetCount() != 0);

    // (598100, 115000) is in the pixel col 50, row 500 (fractional position 50.5, 500.5). 754.60 was the
    // value of col 51, read when the pixel coordinates were rounded instead of truncated.
    EXPECT_NEAR(myValues.Item(0), 755.94, 0.001);

    wxString myTxtValues = "Value of px 598100 - 115000 = ";
    for (unsigned int i = 0; i < myValues.GetCount(); i++) {
        myTxtValues.Append(wxString::Format(" %.2f -", myValues.Item(i)));
    }
    myTxtValues.RemoveLast(1);
    wxLogMessage(myTxtValues);
}

// GeoTIFF of 10 x 5 pixels of 1 x 1, upper left corner at (0, 5): z = 10 * column + 1000 * row, so the pixel
// (0, 0) holds an altitude of 0.
class PixelValueGDAL : public ::testing::Test {
  protected:
    wxFileName m_fileName;

    void SetUp() override {
        GDALAllRegister();
        wxFileName::Mkdir(g_TestPathOutput, wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL);
        m_fileName = wxFileName(g_TestPathOutput, "pixelvalue.tif");
    }
    void TearDown() override {
        GDALDriver* myDriver = GetGDALDriverManager()->GetDriverByName("GTiff");
        myDriver->Delete(m_fileName.GetFullPath().mb_str(wxConvUTF8));
    }

    // creates the raster, sets nodata at pixel (col 2, row 1) if a NoData value is given
    void CreateRaster(bool hasNoData = false, double noData = 0) {
        GDALDriver* myDriver = GetGDALDriverManager()->GetDriverByName("GTiff");
        ASSERT_TRUE(myDriver != nullptr);
        GDALDataset* myDataset =
            myDriver->Create(m_fileName.GetFullPath().mb_str(wxConvUTF8), 10, 5, 1, GDT_Float32, nullptr);
        ASSERT_TRUE(myDataset != nullptr);
        double myGeoTransform[6] = {0.0, 1.0, 0.0, 5.0, 0.0, -1.0};
        myDataset->SetGeoTransform(myGeoTransform);
        float myValues[5 * 10];
        for (int row = 0; row < 5; row++) {
            for (int col = 0; col < 10; col++) {
                myValues[row * 10 + col] = 10.f * col + 1000.f * row;
            }
        }
        if (hasNoData) {
            myValues[1 * 10 + 2] = static_cast<float>(noData);
            myDataset->GetRasterBand(1)->SetNoDataValue(noData);
        }
        ASSERT_EQ(myDataset->GetRasterBand(1)->RasterIO(GF_Write, 0, 0, 10, 5, myValues, 10, 5, GDT_Float32, 0, 0),
                  CE_None);
        GDALClose(myDataset);
    }

    // value at (x, y), or -1 if GetPixelValue fails
    double Value(vrLayerRasterGDAL& layer, double x, double y) {
        wxArrayDouble myValues;
        if (!layer.GetPixelValue(x, y, myValues) || myValues.GetCount() != 1) {
            return -1;
        }
        return myValues.Item(0);
    }
};

TEST_F(PixelValueGDAL, ReadsThePixelContainingThePoint) {
    CreateRaster();
    vrLayerRasterGDAL myLayer;
    ASSERT_TRUE(myLayer.Open(m_fileName, false));

    // anywhere in the pixel (col 3, row 1): x in [3, 4[, y in ]3, 4]
    EXPECT_DOUBLE_EQ(Value(myLayer, 3.25, 3.75), 1030);
    EXPECT_DOUBLE_EQ(Value(myLayer, 3.75, 3.75), 1030);  // right half: was col 4
    EXPECT_DOUBLE_EQ(Value(myLayer, 3.25, 3.25), 1030);  // lower half: was row 2
    EXPECT_DOUBLE_EQ(Value(myLayer, 3.5, 3.5), 1030);    // centre
    EXPECT_DOUBLE_EQ(Value(myLayer, 3.0, 4.0), 1030);    // upper left corner
}

TEST_F(PixelValueGDAL, EdgesOfTheExtent) {
    CreateRaster();
    vrLayerRasterGDAL myLayer;
    ASSERT_TRUE(myLayer.Open(m_fileName, false));

    EXPECT_DOUBLE_EQ(Value(myLayer, 0.0, 5.0), 0);      // upper left corner of the raster
    EXPECT_DOUBLE_EQ(Value(myLayer, 10.0, 0.0), 4090);  // lower right corner: last column and row
    EXPECT_DOUBLE_EQ(Value(myLayer, 9.9, 0.1), 4090);
    EXPECT_DOUBLE_EQ(Value(myLayer, 10.5, 2.0), -1);    // outside
    EXPECT_DOUBLE_EQ(Value(myLayer, 5.0, -0.5), -1);
}

TEST_F(PixelValueGDAL, ZeroIsAValueWithoutNoData) {
    CreateRaster();
    vrLayerRasterGDAL myLayer;
    ASSERT_TRUE(myLayer.Open(m_fileName, false));

    // before, 0 was taken as the NoData value when the raster has none
    EXPECT_DOUBLE_EQ(Value(myLayer, 0.5, 4.5), 0);
}

TEST_F(PixelValueGDAL, NoDataValue) {
    CreateRaster(true, -9999);
    vrLayerRasterGDAL myLayer;
    ASSERT_TRUE(myLayer.Open(m_fileName, false));

    EXPECT_DOUBLE_EQ(Value(myLayer, 2.5, 3.5), -1);  // NoData pixel
    EXPECT_DOUBLE_EQ(Value(myLayer, 0.5, 4.5), 0);   // 0 is still a value
    EXPECT_DOUBLE_EQ(Value(myLayer, 3.5, 3.5), 1030);
}

TEST_F(PixelValueGDAL, NaNNoDataValue) {
    CreateRaster(true, std::numeric_limits<double>::quiet_NaN());
    vrLayerRasterGDAL myLayer;
    ASSERT_TRUE(myLayer.Open(m_fileName, false));

    EXPECT_DOUBLE_EQ(Value(myLayer, 2.5, 3.5), -1);
    EXPECT_DOUBLE_EQ(Value(myLayer, 3.5, 3.5), 1030);
}
