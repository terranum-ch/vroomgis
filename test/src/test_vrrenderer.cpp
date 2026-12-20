/***************************************************************************
 test_vrrender.h
 Rendering array storring vrLayer, vrRender, vrLabel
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

#include "test_param.h"
#include "vrlabel.h"
#include "vrlayermanager.h"
#include "vrlayervectorc2p.h"
#include "vrrealrect.h"
#include "vrrender.h"
#include "vrlabelc2p.h"
#include "vrrenderer.h"
#include "vrrendervectorc2p.h"

class Renderer : public ::testing::Test {
  protected:
    vrLayerManager* m_Manager;
    vrLayer* m_LayerShp;

    void SetUp() override {
        m_LayerShp = nullptr;
        m_Manager = new vrLayerManager;
        EXPECT_TRUE(m_Manager->Open(wxFileName(g_TestPath, g_TestFileSHP)));
        m_LayerShp = m_Manager->GetLayer(wxFileName(g_TestPath, g_TestFileSHP));
        EXPECT_TRUE(m_LayerShp != nullptr);
    }

    virtual void tearDown() {
        delete m_Manager;
    }
};

TEST_F(Renderer, RendererCreate) {
    EXPECT_TRUE(m_Manager != nullptr);
    EXPECT_TRUE(m_LayerShp != nullptr);

    vrRenderer myRenderer(m_LayerShp);
    EXPECT_EQ(myRenderer.GetLayer()->GetType(), vrDRIVER_VECTOR_SHP);

    EXPECT_EQ(myRenderer.GetRender()->GetType(), vrRENDER_VECTOR);
    EXPECT_EQ(myRenderer.GetLabel()->GetColor(), *wxBLACK);
}

TEST_F(Renderer, RenderCreate) {
    // vrRenderRaster * myRenderRaster = new vrRenderRaster();
    vrRenderVector* myRenderVector = new vrRenderVector();

    // crash
    // vrRenderer myRenderer(m_LayerShp, myRenderRaster);

    // ok
    vrRenderer myRenderer(m_LayerShp, myRenderVector);
}

// C2P project (SQLite) with three point layers. Layers 0 (dips) and 1 (polygons) have a dedicated render,
// layer 2 has none: the renderer must still get a valid default render.
class RendererC2P : public ::testing::Test {
  protected:
    wxFileName m_fileName;

    void SetUp() override {
        GDALAllRegister();
        wxFileName::Mkdir(g_TestPathOutput, wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL);
        m_fileName = wxFileName(GetTestOutputDir(), "renderer_layers.c2p");
        if (m_fileName.Exists()) {
            wxRemoveFile(m_fileName.GetFullPath());
        }

        GDALDriver* myDriver = GetGDALDriverManager()->GetDriverByName("SQLite");
        ASSERT_TRUE(myDriver != nullptr);
        GDALDataset* myDataset = myDriver->Create(m_fileName.GetFullPath().mb_str(wxConvUTF8), 0, 0, 0, GDT_Unknown,
                                                  nullptr);
        ASSERT_TRUE(myDataset != nullptr);
        const char* myLayerNames[] = {"CT_DIP", "CT_POLYGON", "CT_OTHER"};
        for (const char* myName : myLayerNames) {
            OGRLayer* myLayer = myDataset->CreateLayer(myName, nullptr, wkbPoint, nullptr);
            ASSERT_TRUE(myLayer != nullptr);
            // two points and a dip without position, stored at (NoData, NoData)
            const double myCoords[3][2] = {{5, 5}, {7, 8}, {-9999, -9999}};
            for (const auto& myCoord : myCoords) {
                OGRFeature* myFeature = OGRFeature::CreateFeature(myLayer->GetLayerDefn());
                OGRPoint myPoint(myCoord[0], myCoord[1]);
                myFeature->SetGeometry(&myPoint);
                ASSERT_EQ(myLayer->CreateFeature(myFeature), OGRERR_NONE);
                OGRFeature::DestroyFeature(myFeature);
            }
        }
        GDALClose(myDataset);
    }

    void TearDown() override {
        wxRemoveFile(m_fileName.GetFullPath());
    }

    // file name with the layer number in the extension, as expected by vrLayerVectorC2P::Open
    wxFileName LayerFileName(int layerindex) {
        return wxFileName(m_fileName.GetPath(), wxString::Format("renderer_layers.c2p %d", layerindex));
    }
};

TEST_F(RendererC2P, DefaultRenderForEachLayerType) {
    vrLayerVectorC2P myDips;
    ASSERT_TRUE(myDips.Open(LayerFileName(0)));
    vrRenderer myDipsRenderer(&myDips);
    ASSERT_TRUE(myDipsRenderer.GetRender() != nullptr);
    EXPECT_EQ(myDipsRenderer.GetRender()->GetType(), vrRENDER_VECTOR_C2P_DIPS);

    vrLayerVectorC2P myPolygons;
    ASSERT_TRUE(myPolygons.Open(LayerFileName(1)));
    vrRenderer myPolyRenderer(&myPolygons);
    ASSERT_TRUE(myPolyRenderer.GetRender() != nullptr);
    EXPECT_EQ(myPolyRenderer.GetRender()->GetType(), vrRENDER_VECTOR_C2P_POLY);
}

TEST_F(RendererC2P, UnsupportedLayerTypeGetsDefaultRender) {
    vrLayerVectorC2P myLayer;
    ASSERT_TRUE(myLayer.Open(LayerFileName(2)));
    EXPECT_EQ(myLayer.GetActiveLayerType(), 2);

    // m_render used to be left uninitialized here, and deleted by the destructor
    vrRenderer myRenderer(&myLayer);
    ASSERT_TRUE(myRenderer.GetRender() != nullptr);
    EXPECT_EQ(myRenderer.GetRender()->GetType(), vrRENDER_VECTOR);
    EXPECT_TRUE(myRenderer.GetLabel() != nullptr);
}

TEST_F(RendererC2P, DrawUnsupportedLayerTypeDoesNotCrash) {
    vrLayerVectorC2P myLayer;
    ASSERT_TRUE(myLayer.Open(LayerFileName(2)));
    vrRenderer myRenderer(&myLayer);

    // the point is drawn through vrLayerVectorC2P::_DrawPoint, which must not cast the default vector render
    // into a dips render
    wxBitmap myBmp(100, 100);
    vrRealRect myExtent(0, 10, 10, -10);
    EXPECT_TRUE(myLayer.GetData(&myBmp, myExtent, 0.1, myRenderer.GetRender(), myRenderer.GetLabel()));
    EXPECT_EQ(myLayer.GetObjectDrawn(), 0);
}

TEST_F(RendererC2P, ExtentWithoutNoDataPoints) {
    vrLayerVectorC2P myLayer;
    ASSERT_TRUE(myLayer.Open(LayerFileName(0)));
    vrRealRect myExtent;
    ASSERT_TRUE(myLayer.GetExtent(myExtent));
    // the (-9999, -9999) point used to be part of the extent
    EXPECT_DOUBLE_EQ(myExtent.GetLeft(), 5);
    EXPECT_DOUBLE_EQ(myExtent.GetRight(), 7);
    EXPECT_DOUBLE_EQ(wxMax(myExtent.GetTop(), myExtent.GetBottom()), 8);
    EXPECT_DOUBLE_EQ(wxMin(myExtent.GetTop(), myExtent.GetBottom()), 5);
}

TEST_F(RendererC2P, DrawDipsWithFastDC) {
    vrLayerVectorC2P myLayer;
    ASSERT_TRUE(myLayer.Open(LayerFileName(0)));
    vrRenderVectorC2PDips myRender;
    wxBitmap myBmp(100, 100);
    EXPECT_TRUE(myLayer.GetData(&myBmp, vrRealRect(0, 10, 10, -10), 0.1, &myRender));
    long myDrawn = myLayer.GetObjectDrawn();
    myRender.SetUseFastAndUglyDC(true);  // transparency is 0: used to give a plain wxDC without graphics context
    EXPECT_TRUE(myLayer.GetData(&myBmp, vrRealRect(0, 10, 10, -10), 0.1, &myRender));
    EXPECT_EQ(myLayer.GetObjectDrawn(), myDrawn);
    EXPECT_EQ(myDrawn, 2);
}

TEST(C2PDipText, SelectionIsNotTheFid) {
    vrLabelC2P myLabel;
    OGRPoint myPoint(5, 5);
    // FID 1 used to mean "selected"
    ASSERT_TRUE(myLabel.AddFeature(1, &myPoint, "45"));
    EXPECT_FALSE(myLabel.m_actualSelected);

    myLabel.SetFeatureSelected(true);
    ASSERT_TRUE(myLabel.AddFeature(7, &myPoint, "45"));
    EXPECT_TRUE(myLabel.m_actualSelected);

    // not a point
    OGRLineString myLine;
    EXPECT_FALSE(myLabel.AddFeature(8, &myLine, "45"));
}
