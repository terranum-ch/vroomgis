/***************************************************************************
 test_vrlayervectorOGR.h
 Test the OGR Layers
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
#include <wx/file.h>

#include "test_param.h"  //for test parameters
#include "vrlayermanager.h"
#include "vrlayervector.h"
#include "vrrealrect.h"
#include "vrrender.h"

class LayerVectorOGR : public ::testing::Test {
    void SetUp() override {
        // init lib.
        OGRRegisterAll();
        GDALAllRegister();
    }
};

TEST_F(LayerVectorOGR, OpenLayerVectorOGR) {
    // init lib.
    vrLayerManager myManager;

    vrLayerVectorOGR myLayer;
    EXPECT_EQ(myLayer.Open(wxFileName(g_TestPath, g_TestFileSHP), true), true);
    EXPECT_EQ(myLayer.GetType(), vrDRIVER_VECTOR_SHP);
    EXPECT_TRUE(myLayer.IsOK());
    EXPECT_EQ(myLayer.Open(wxFileName(g_TestPath, g_TestFileSHP), true), true);
}

TEST_F(LayerVectorOGR, OpenLayerVectorOGRFailled) {
    vrLayerVectorOGR myLayer;
    EXPECT_EQ(myLayer.Open(wxFileName(g_TestPath, g_TestFileMisc), false), false);
    EXPECT_EQ(myLayer.IsOK(), false);
}

TEST_F(LayerVectorOGR, GetExtentVectorOGR) {
    vrRealRect myExtent;
    EXPECT_TRUE(myExtent.IsEmpty());

    // extent failed, layer not opened
    vrLayerVectorOGR myLayer;
    EXPECT_FALSE(myLayer.GetExtent(myExtent));

    // extent ok for layer ogr
    EXPECT_EQ(myLayer.Open(wxFileName(g_TestPath, g_TestFileSHP), false), true);
    EXPECT_EQ(myLayer.IsOK(), true);
    EXPECT_TRUE(myLayer.GetExtent(myExtent));
    EXPECT_EQ((int)myExtent.GetLeft(), 598000);
    EXPECT_EQ((int)myExtent.GetTop(), 117200);
    EXPECT_EQ((int)myExtent.GetRight(), 598662);
    EXPECT_EQ((int)myExtent.GetBottom(), 114173);
}

TEST_F(LayerVectorOGR, GettingGeometry) {
    vrLayerVectorOGR myLayer;

    // layer not opened
    OGRFeature* myFeat = myLayer.GetFeature(0);
    EXPECT_TRUE(myFeat == nullptr);

    EXPECT_EQ(myLayer.Open(wxFileName(g_TestPath, g_TestFileSHP2), false), true);
    EXPECT_EQ(myLayer.IsOK(), true);

    OGRFeature* myGeom = nullptr;
    myGeom = myLayer.GetFeature(0);
    EXPECT_TRUE(myGeom != nullptr);

    OGRLineString* myLine = (OGRLineString*)myGeom->GetGeometryRef();
    wxLogMessage("line returned start here : %.4f | %.4f and contain %d vertex", myLine->getX(0), myLine->getY(0),
                 myLine->getNumPoints());

    OGRFeature::DestroyFeature(myGeom);
}

TEST_F(LayerVectorOGR, GettingGeometryType) {
    vrLayerVectorOGR myLayer;

    // layer not opened
    EXPECT_TRUE(myLayer.GetGeometryType() == wkbUnknown);

    EXPECT_EQ(myLayer.Open(wxFileName(g_TestPath, g_TestFileSHP2), false), true);
    EXPECT_EQ(myLayer.IsOK(), true);
    EXPECT_EQ(myLayer.GetGeometryType(), wkbLineString);

    EXPECT_EQ(myLayer.Open(wxFileName(g_TestPath, g_TestFileSHP), false), true);
    EXPECT_EQ(myLayer.GetGeometryType(), wkbPolygon);
}

TEST_F(LayerVectorOGR, GettingNextGeometry) {
    wxLogMessage("Testing getting next data for layer");

    vrLayerVectorOGR myLayer;
    EXPECT_EQ(myLayer.Open(wxFileName(g_TestPath, g_TestFileSHP2), false), true);
    EXPECT_EQ(myLayer.IsOK(), true);

    bool restart = true;
    OGRFeature* myFeat = nullptr;
    int iCount = 0;

    while (1) {
        myFeat = myLayer.GetNextFeature(restart);
        restart = false;
        if (myFeat == nullptr) {
            break;
        }

        wxLogMessage("oid : %ld contain %d vertex", myFeat->GetFID(),
                     (((OGRLineString*)myFeat->GetGeometryRef())->getNumPoints()));
        iCount++;
        OGRFeature::DestroyFeature(myFeat);
    }
    wxLogMessage("%d feature readed", iCount);
    EXPECT_EQ(iCount, 45);
}

// Shapefile whose first feature has no geometry, followed by a point at (5, 5)
TEST_F(LayerVectorOGR, FeatureWithoutGeometry) {
    wxFileName::Mkdir(g_TestPathOutput, wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL);
    wxFileName myFileName(GetTestOutputDir(), "nullgeometry.shp");
    GDALDriver* myDriver = GetGDALDriverManager()->GetDriverByName("ESRI Shapefile");
    ASSERT_TRUE(myDriver != nullptr);
    if (myFileName.Exists()) {
        myDriver->Delete(myFileName.GetFullPath().mb_str(wxConvUTF8));
    }

    {
        vrLayerVectorOGR myLayer;
        ASSERT_TRUE(myLayer.Create(myFileName, wkbPoint));
        EXPECT_NE(myLayer.AddFeature(nullptr), wxNOT_FOUND);
        OGRPoint myPoint(5, 5);
        EXPECT_NE(myLayer.AddFeature(&myPoint), wxNOT_FOUND);
    }

    {
        vrLayerVectorOGR myLayer;
        ASSERT_TRUE(myLayer.Open(myFileName, false));
        EXPECT_EQ(myLayer.GetFeatureCount(false), 2);

        // the geometry type comes from the first feature having a geometry (used to crash on the first feature)
        EXPECT_EQ(wkbFlatten(myLayer.GetGeometryType()), wkbPoint);

        // drawing skips the feature without geometry (used to crash) and draws the point
        vrRenderVector myRender;
        wxBitmap myBmp(100, 100);
        vrRealRect myExtent(0, 10, 10, -10);
        EXPECT_TRUE(myLayer.GetData(&myBmp, myExtent, 0.1, &myRender));
        EXPECT_EQ(myLayer.GetObjectDrawn(), 1);
    }

    myDriver->Delete(myFileName.GetFullPath().mb_str(wxConvUTF8));
}

// threaded engine: the vector layer image is transparent where nothing is drawn
TEST_F(LayerVectorOGR, GetDataThread) {
    wxFileName::Mkdir(g_TestPathOutput, wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL);
    wxFileName myFileName(GetTestOutputDir(), "thread_points.shp");
    GDALDriver* myDriver = GetGDALDriverManager()->GetDriverByName("ESRI Shapefile");
    ASSERT_TRUE(myDriver != nullptr);
    if (myFileName.Exists()) {
        myDriver->Delete(myFileName.GetFullPath().mb_str(wxConvUTF8));
    }
    {
        vrLayerVectorOGR myLayer;
        ASSERT_TRUE(myLayer.Create(myFileName, wkbPoint));
        OGRPoint myPoint(5, 5);
        EXPECT_NE(myLayer.AddFeature(&myPoint), wxNOT_FOUND);
    }

    {
        vrLayerVectorOGR myLayer;
        ASSERT_TRUE(myLayer.Open(myFileName, false));
        vrRenderVector myRender;
        myRender.SetColorPen(*wxRED);
        myRender.SetSize(5);
        wxImage myImg(100, 100);
        // vector layers weren't drawn at all by the threaded engine
        ASSERT_TRUE(myLayer.GetDataThread(&myImg, vrRealRect(0, 10, 10, -10), 0.1, &myRender));
        ASSERT_TRUE(myImg.HasAlpha());
        EXPECT_EQ(myLayer.GetObjectDrawn(), 1);

        // nothing drawn in the corner: transparent
        EXPECT_EQ(myImg.GetAlpha(5, 5), 0);
        // the point at (5, 5) is in the middle of the image: opaque red
        EXPECT_EQ(myImg.GetAlpha(50, 50), 255);
        EXPECT_EQ(myImg.GetRed(50, 50), 255);
        EXPECT_EQ(myImg.GetGreen(50, 50), 0);
        EXPECT_EQ(myImg.GetBlue(50, 50), 0);
    }
    myDriver->Delete(myFileName.GetFullPath().mb_str(wxConvUTF8));
}

TEST_F(LayerVectorOGR, DrawSkipsUnsupportedGeometry) {
    wxFileName myFileName(GetTestOutputDir(), "collection.geojson");
    wxFile myFile(myFileName.GetFullPath(), wxFile::write);
    ASSERT_TRUE(myFile.IsOpened());
    myFile.Write(R"({"type": "FeatureCollection", "features": [
        {"type": "Feature", "properties": {}, "geometry": {"type": "GeometryCollection", "geometries": [
            {"type": "Point", "coordinates": [1, 1]}]}},
        {"type": "Feature", "properties": {}, "geometry": {"type": "Point", "coordinates": [5, 5]}},
        {"type": "Feature", "properties": {}, "geometry": {"type": "Point", "coordinates": [6, 6]}}]})");
    myFile.Close();

    vrLayerVectorOGR myLayer;
    ASSERT_TRUE(myLayer.Open(myFileName, false));
    vrRenderVector myRender;
    wxBitmap myBmp(100, 100);
    // the collection used to stop the drawing: the two points weren't drawn
    EXPECT_TRUE(myLayer.GetData(&myBmp, vrRealRect(0, 10, 10, -10), 0.1, &myRender));
    EXPECT_EQ(myLayer.GetObjectDrawn(), 2);
}

TEST_F(LayerVectorOGR, OpenWithoutLayerClosesDataset) {
    // a SQLite database without layer opens, but has no layer 0
    wxFileName myFileName(GetTestOutputDir(), "empty.sqlite");
    if (myFileName.Exists()) {
        wxRemoveFile(myFileName.GetFullPath());
    }
    GDALDriver* myDriver = GetGDALDriverManager()->GetDriverByName("SQLite");
    ASSERT_TRUE(myDriver != nullptr);
    GDALDataset* myDataset =
        myDriver->Create(myFileName.GetFullPath().mb_str(wxConvUTF8), 0, 0, 0, GDT_Unknown, nullptr);
    ASSERT_TRUE(myDataset != nullptr);
    GDALClose(myDataset);

    vrLayerVectorOGR myLayer;
    EXPECT_FALSE(myLayer.Open(myFileName, false));
    // the dataset used to stay open
    EXPECT_TRUE(myLayer.m_dataset == nullptr);
}
