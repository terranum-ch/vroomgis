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

#include <functional>
#include <limits>

#include "test_param.h"  //for test parameters
#include "vrlayer.h"
#include "vrlayermanager.h"
#include "vrlayerraster.h"
#include "vrlayervector.h"
#include "vrrealrect.h"
#include "vrrender.h"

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
        m_fileName = wxFileName(GetTestOutputDir(), "pixelvalue.tif");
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

// Byte rasters of 10 x 5 pixels of 1 x 1, upper left corner at (0, 5), drawn on a bitmap of the same size: each
// raster pixel gives one bitmap pixel.
class RasterDrawGDAL : public ::testing::Test {
  protected:
    wxArrayString m_files;

    void SetUp() override {
        GDALAllRegister();
        wxFileName::Mkdir(g_TestPathOutput, wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL);
    }

    void TearDown() override {
        for (unsigned int i = 0; i < m_files.GetCount(); i++) {
            GDALDeleteDataset(nullptr, m_files[i].mb_str(wxConvUTF8));
        }
    }

    // value(band, col, row) gives the pixel values. Returns the file name.
    wxFileName CreateTiff(const wxString& name, int bands, std::function<GByte(int, int, int)> value,
                          char** options = nullptr) {
        wxFileName myFileName(GetTestOutputDir(), name);
        GDALDriver* myDriver = GetGDALDriverManager()->GetDriverByName("GTiff");
        GDALDataset* myDataset =
            myDriver->Create(myFileName.GetFullPath().mb_str(wxConvUTF8), 10, 5, bands, GDT_Byte, options);
        EXPECT_TRUE(myDataset != nullptr);
        double myGeoTransform[6] = {0.0, 1.0, 0.0, 5.0, 0.0, -1.0};
        myDataset->SetGeoTransform(myGeoTransform);
        for (int b = 1; b <= bands; b++) {
            GByte myValues[5 * 10];
            for (int row = 0; row < 5; row++) {
                for (int col = 0; col < 10; col++) {
                    myValues[row * 10 + col] = value(b, col, row);
                }
            }
            EXPECT_EQ(myDataset->GetRasterBand(b)->RasterIO(GF_Write, 0, 0, 10, 5, myValues, 10, 5, GDT_Byte, 0, 0),
                      CE_None);
        }
        GDALClose(myDataset);
        m_files.Add(myFileName.GetFullPath());
        return myFileName;
    }

    // draws the layer on a blue bitmap
    wxImage Draw(vrLayerRasterGDAL& layer, int transparency = 0) {
        wxBitmap myBmp(10, 5);
        {
            wxMemoryDC myDC(myBmp);
            myDC.SetBackground(*wxBLUE_BRUSH);
            myDC.Clear();
        }
        vrRenderRaster myRender;
        myRender.SetTransparency(transparency);
        EXPECT_TRUE(layer.GetData(&myBmp, vrRealRect(0, 5, 10, -5), 1.0, &myRender));
        return myBmp.ConvertToImage();
    }
};

TEST_F(RasterDrawGDAL, TwoBands) {
    // band 1: grey values 0 to 180, band 2 (e.g. alpha) ignored
    wxFileName myFileName = CreateTiff("twobands.tif", 2, [](int band, int col, int row) {
        return static_cast<GByte>(band == 1 ? 20 * col : 255);
    });
    vrLayerRasterGDAL myLayer;
    ASSERT_TRUE(myLayer.Open(myFileName, false));
    wxImage myImg = Draw(myLayer);

    // stretched from min (0) to max (180): first column black, last column white (used to be undefined memory)
    for (int row = 0; row < 5; row++) {
        EXPECT_EQ(myImg.GetRed(0, row), 0);
        EXPECT_EQ(myImg.GetRed(9, row), 255);
        for (int col = 0; col < 10; col++) {
            EXPECT_EQ(myImg.GetRed(col, row), myImg.GetGreen(col, row));
            EXPECT_EQ(myImg.GetRed(col, row), myImg.GetBlue(col, row));
        }
    }
}

TEST_F(RasterDrawGDAL, ThreeBandsWithoutRGBInterpretation) {
    // PHOTOMETRIC=MINISBLACK: band 1 is "gray", bands 2 and 3 are "undefined". Band 1 used to be skipped, leaving
    // the red channel undefined.
    char** myOptions = CSLSetNameValue(nullptr, "PHOTOMETRIC", "MINISBLACK");
    wxFileName myFileName = CreateTiff(
        "threebands.tif", 3, [](int band, int col, int row) { return static_cast<GByte>(band == 1 ? 200 : 150 / (band - 1)); },
        myOptions);
    CSLDestroy(myOptions);
    vrLayerRasterGDAL myLayer;
    ASSERT_TRUE(myLayer.Open(myFileName, false));
    ASSERT_EQ(myLayer.m_dataset->GetRasterBand(1)->GetColorInterpretation(), GCI_GrayIndex);

    wxImage myImg = Draw(myLayer);
    EXPECT_EQ(myImg.GetRed(4, 2), 200);
    EXPECT_EQ(myImg.GetGreen(4, 2), 150);
    EXPECT_EQ(myImg.GetBlue(4, 2), 75);
}

TEST_F(RasterDrawGDAL, PaletteIndexOutsideColourTable) {
    // columns 0 - 4: index 1 (green), columns 5 - 9: index 5, outside the 2 entries table
    wxFileName myTiff = CreateTiff("palette.tif", 1, [](int band, int col, int row) {
        return static_cast<GByte>(col < 5 ? 1 : 5);
    });

    // a VRT keeps the colour table as is (a GeoTIFF would extend it to 256 entries)
    wxFileName myVrt(GetTestOutputDir(), "palette.vrt");
    GDALDataset* mySource = (GDALDataset*)GDALOpen(myTiff.GetFullPath().mb_str(wxConvUTF8), GA_ReadOnly);
    ASSERT_TRUE(mySource != nullptr);
    GDALDataset* myVrtDataset = GetGDALDriverManager()->GetDriverByName("VRT")->CreateCopy(
        myVrt.GetFullPath().mb_str(wxConvUTF8), mySource, FALSE, nullptr, nullptr, nullptr);
    ASSERT_TRUE(myVrtDataset != nullptr);
    m_files.Add(myVrt.GetFullPath());
    GDALColorTable myTable;
    GDALColorEntry myRed = {255, 0, 0, 255};
    GDALColorEntry myGreen = {0, 255, 0, 255};
    myTable.SetColorEntry(0, &myRed);
    myTable.SetColorEntry(1, &myGreen);
    myVrtDataset->GetRasterBand(1)->SetColorInterpretation(GCI_PaletteIndex);
    myVrtDataset->GetRasterBand(1)->SetColorTable(&myTable);
    // the VRT references the source: close it first
    GDALClose(myVrtDataset);
    GDALClose(mySource);

    vrLayerRasterGDAL myLayer;
    ASSERT_TRUE(myLayer.Open(myVrt, false));
    ASSERT_EQ(myLayer.m_dataset->GetRasterBand(1)->GetColorTable()->GetColorEntryCount(), 2);

    // used to dereference a null colour entry
    wxImage myImg = Draw(myLayer);
    EXPECT_EQ(myImg.GetRed(2, 2), 0);
    EXPECT_EQ(myImg.GetGreen(2, 2), 255);
    EXPECT_EQ(myImg.GetBlue(2, 2), 0);
    // outside the colour table: white
    EXPECT_EQ(myImg.GetRed(7, 2), 255);
    EXPECT_EQ(myImg.GetGreen(7, 2), 255);
    EXPECT_EQ(myImg.GetBlue(7, 2), 255);
}

TEST_F(RasterDrawGDAL, StatisticsWithMinimumZero) {
    wxFileName myFileName = CreateTiff("minzero.tif", 1, [](int band, int col, int row) {
        return static_cast<GByte>(10 * col);
    });
    vrLayerRasterGDAL myLayer;
    ASSERT_TRUE(myLayer.Open(myFileName, false));
    EXPECT_FALSE(myLayer._HasStat());

    Draw(myLayer);
    // a minimum of 0 is valid: statistics are kept (they used to be computed again at each drawing)
    EXPECT_TRUE(myLayer._HasStat());
    EXPECT_DOUBLE_EQ(myLayer.m_oneBandMin, 0.0);
    EXPECT_DOUBLE_EQ(myLayer.m_oneBandMax, 90.0);
}

TEST_F(RasterDrawGDAL, ThreadedDrawWithTransparency) {
    // no NoData: the image has no alpha channel
    wxFileName myFileName = CreateTiff("thread.tif", 1, [](int band, int col, int row) {
        return static_cast<GByte>(10 * col);
    });
    vrLayerRasterGDAL myLayer;
    ASSERT_TRUE(myLayer.Open(myFileName, false));

    vrRenderRaster myRender;
    myRender.SetTransparency(50);
    wxImage myImg(10, 5);
    // used to write into a null alpha buffer
    EXPECT_TRUE(myLayer.GetDataThread(&myImg, vrRealRect(0, 5, 10, -5), 1.0, &myRender));
    EXPECT_TRUE(myImg.IsOk());
}

TEST_F(RasterDrawGDAL, ThreadedDrawIsTransparentOutsideRaster) {
    wxFileName myFileName = CreateTiff("threadalpha.tif", 1, [](int band, int col, int row) {
        return static_cast<GByte>(10 * col);
    });
    vrLayerRasterGDAL myLayer;
    ASSERT_TRUE(myLayer.Open(myFileName, false));

    // display twice as wide as the raster: the right half has no raster
    vrRenderRaster myRender;
    wxImage myImg(20, 5);
    ASSERT_TRUE(myLayer.GetDataThread(&myImg, vrRealRect(0, 5, 20, -5), 1.0, &myRender));
    ASSERT_EQ(myImg.GetSize(), wxSize(20, 5));
    ASSERT_TRUE(myImg.HasAlpha());
    // outside of the raster: transparent (used to be opaque, hiding the layers below)
    EXPECT_EQ(myImg.GetAlpha(15, 2), 0);
    // raster: opaque, stretched grey values (0 - 90)
    EXPECT_EQ(myImg.GetAlpha(4, 2), 255);
    EXPECT_EQ(myImg.GetRed(0, 2), 0);
    EXPECT_EQ(myImg.GetRed(9, 2), 255);
}

TEST_F(RasterDrawGDAL, PixelSizeWithoutGeoTransform) {
    wxFileName myFileName(GetTestOutputDir(), "nogeotransform.tif");
    GDALDataset* myDataset = GetGDALDriverManager()->GetDriverByName("GTiff")->Create(myFileName.GetFullPath().mb_str(wxConvUTF8), 4, 4,
                                                                   1, GDT_Byte, nullptr);
    ASSERT_TRUE(myDataset != nullptr);
    GDALClose(myDataset);
    m_files.Add(myFileName.GetFullPath());

    vrLayerRasterGDAL myLayer;
    ASSERT_TRUE(myLayer.Open(myFileName, false));
    // used to read an empty array
    EXPECT_DOUBLE_EQ(myLayer.GetPixelWidth(), 0.0);
    EXPECT_DOUBLE_EQ(myLayer.GetPixelHeight(), 0.0);
}

TEST_F(RasterDrawGDAL, BuildOverviewsRestoresConfig) {
    wxFileName myFileName = CreateTiff("overviews.tif", 1, [](int band, int col, int row) {
        return static_cast<GByte>(col);
    });
    ASSERT_TRUE(CPLGetConfigOption("USE_RRD", nullptr) == nullptr);
    vrLayerRasterGDAL myLayer;
    ASSERT_TRUE(myLayer.Open(myFileName, false));
    wxArrayInt myFactors;
    myFactors.Add(2);
    EXPECT_TRUE(myLayer.BuildOverviews(myFactors, vrOVERVIEW_NEAREST));
    // USE_RRD used to stay set for the whole process
    EXPECT_TRUE(CPLGetConfigOption("USE_RRD", nullptr) == nullptr);
    myLayer._Close();
    wxRemoveFile(wxFileName(myFileName.GetPath(), "overviews.aux").GetFullPath());
}

TEST_F(RasterDrawGDAL, ReopenResetsExtent) {
    wxFileName myFirst = CreateTiff("first.tif", 1, [](int band, int col, int row) { return static_cast<GByte>(1); });
    // second raster: 10 x 5 pixels too, but shifted
    wxFileName mySecond(GetTestOutputDir(), "second.tif");
    {
        GDALDataset* myDataset = GetGDALDriverManager()->GetDriverByName("GTiff")->Create(
            mySecond.GetFullPath().mb_str(wxConvUTF8), 10, 5, 1, GDT_Byte, nullptr);
        ASSERT_TRUE(myDataset != nullptr);
        double myGeoTransform[6] = {100.0, 1.0, 0.0, 205.0, 0.0, -1.0};
        myDataset->SetGeoTransform(myGeoTransform);
        GDALClose(myDataset);
        m_files.Add(mySecond.GetFullPath());
    }

    vrLayerRasterGDAL myLayer;
    vrRealRect myExtent;
    ASSERT_TRUE(myLayer.Open(myFirst, false));
    ASSERT_TRUE(myLayer.GetExtent(myExtent));
    EXPECT_DOUBLE_EQ(myExtent.GetLeft(), 0);

    ASSERT_TRUE(myLayer.Open(mySecond, false));
    ASSERT_TRUE(myLayer.GetExtent(myExtent));
    // used to give the extent of the first raster
    EXPECT_DOUBLE_EQ(myExtent.GetLeft(), 100);
}
