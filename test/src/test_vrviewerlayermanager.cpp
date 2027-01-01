/***************************************************************************
 test_vrviewerlayermanager.h
 Manage a view for the viewer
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
#include "vrlayervector.h"
#include "vroomgis.h"

class ViewerLayerManager : public ::testing::Test {
  protected:
    vrLayerManager* m_LayerManager;
    vrViewerLayerManager* m_ViewManager;

    void SetUp() override {
        m_LayerManager = new vrLayerManager();
        m_ViewManager = nullptr;
        vrViewerDisplay* myDisplay = nullptr;
        // will be destroyed by layermanager.
        m_ViewManager = new vrViewerLayerManager(m_LayerManager, nullptr, myDisplay);

        // try to add the viewer. But was already added by ctor.
        EXPECT_EQ(m_LayerManager->AddViewerLayerManager(m_ViewManager), false);
    }

    virtual void tearDown() {
        delete m_LayerManager;
    }
};

TEST_F(ViewerLayerManager, AddViewerLayerManager) {
    // adding two times the same viewermanager is not permitted
    EXPECT_FALSE(m_LayerManager->AddViewerLayerManager(m_ViewManager));
    vrViewerLayerManager* myManager2 = new vrViewerLayerManager(m_LayerManager, nullptr, nullptr);

    // allready added by ctor
    EXPECT_FALSE(m_LayerManager->AddViewerLayerManager(myManager2));
}

TEST_F(ViewerLayerManager, OpenGISDataViewerManager) {
    // open data
    EXPECT_TRUE(m_LayerManager->Open(wxFileName(g_TestPath, g_TestFileSHP)));
    vrLayer* myTestSHPLayer = nullptr;
    myTestSHPLayer = m_LayerManager->GetLayer(wxFileName(g_TestPath, g_TestFileSHP));
    EXPECT_TRUE(myTestSHPLayer != nullptr);
    EXPECT_EQ(myTestSHPLayer->GetType(), vrDRIVER_VECTOR_SHP);

    // open data 2
    EXPECT_TRUE(m_LayerManager->Open(wxFileName(g_TestPath, g_TestFileJPEG)));
    vrLayer* myTestJpegLayer = nullptr;
    myTestJpegLayer = m_LayerManager->GetLayer(wxFileName(g_TestPath, g_TestFileJPEG));
    EXPECT_TRUE(myTestJpegLayer != nullptr);
    EXPECT_EQ(myTestJpegLayer->GetType(), vrDRIVER_RASTER_JPEG);

    // add data to the viewermanager
    EXPECT_TRUE(m_ViewManager->Add(-1, myTestSHPLayer));
    EXPECT_TRUE(m_ViewManager->Add(0, myTestJpegLayer));
}

TEST_F(ViewerLayerManager, GetRenderer) {
    // open data
    EXPECT_TRUE(m_LayerManager->Open(wxFileName(g_TestPath, g_TestFileSHP)));
    vrLayer* myTestSHPLayer = nullptr;
    myTestSHPLayer = m_LayerManager->GetLayer(wxFileName(g_TestPath, g_TestFileSHP));
    EXPECT_TRUE(myTestSHPLayer != nullptr);
    EXPECT_EQ(myTestSHPLayer->GetType(), vrDRIVER_VECTOR_SHP);

    // add data to the viewermanager
    EXPECT_TRUE(m_ViewManager->Add(-1, myTestSHPLayer));

    // renderer should be accessible
    vrRenderer* myRenderer = m_ViewManager->GetRenderer(0);
    EXPECT_TRUE(myRenderer != nullptr);
    EXPECT_EQ(myRenderer->GetLayer(), myTestSHPLayer);

    // when adding, status should be visible
    EXPECT_TRUE(myRenderer->GetVisible());

    // trying to get out bounds renderer
    myRenderer = m_ViewManager->GetRenderer(12);
    EXPECT_TRUE(myRenderer == nullptr);

    // first index past the end, and wxNOT_FOUND (as returned by an empty selection)
    EXPECT_TRUE(m_ViewManager->GetRenderer(1) == nullptr);
    EXPECT_TRUE(m_ViewManager->GetRenderer(wxNOT_FOUND) == nullptr);
}

TEST_F(ViewerLayerManager, GetRendererEmpty) {
    // no renderer: every index is out of bounds (GetCount() - 1 used to wrap around)
    EXPECT_EQ(m_ViewManager->GetCount(), 0);
    EXPECT_TRUE(m_ViewManager->GetRenderer(0) == nullptr);
    EXPECT_TRUE(m_ViewManager->GetRenderer(1) == nullptr);
    EXPECT_TRUE(m_ViewManager->GetRenderer(wxNOT_FOUND) == nullptr);
}

TEST_F(ViewerLayerManager, Remove) {
    // open data
    EXPECT_TRUE(m_LayerManager->Open(wxFileName(g_TestPath, g_TestFileSHP)));
    vrLayer* myTestSHPLayer = nullptr;
    myTestSHPLayer = m_LayerManager->GetLayer(wxFileName(g_TestPath, g_TestFileSHP));
    EXPECT_TRUE(myTestSHPLayer != nullptr);
    EXPECT_EQ(myTestSHPLayer->GetType(), vrDRIVER_VECTOR_SHP);

    // add data to the viewermanager
    EXPECT_TRUE(m_ViewManager->Add(-1, myTestSHPLayer));

    // renderer should be accessible
    vrRenderer* myRenderer = m_ViewManager->GetRenderer(0);
    EXPECT_TRUE(myRenderer != nullptr);
    EXPECT_EQ(myRenderer->GetLayer(), myTestSHPLayer);

    // testing deleting
    EXPECT_EQ(m_ViewManager->Remove(myRenderer), true);
    EXPECT_EQ(m_ViewManager->Remove(myRenderer), false);
}

TEST_F(ViewerLayerManager, MoveLayer) {
    wxLogMessage("Testing moving layer");
    EXPECT_TRUE(m_LayerManager->Open(wxFileName(g_TestPath, g_TestFileSHP)));
    EXPECT_TRUE(m_LayerManager->Open(wxFileName(g_TestPath, g_TestFileMNT)));
    EXPECT_TRUE(m_LayerManager->Open(wxFileName(g_TestPath, g_TestFileJPEG)));
    EXPECT_EQ(m_LayerManager->GetCount(), 3);

    vrLayer* myLayer1 = m_LayerManager->GetLayer(wxFileName(g_TestPath, g_TestFileJPEG));
    vrLayer* myLayer2 = m_LayerManager->GetLayer(wxFileName(g_TestPath, g_TestFileMNT));
    vrLayer* myLayer3 = m_LayerManager->GetLayer(wxFileName(g_TestPath, g_TestFileSHP));

    EXPECT_TRUE(m_ViewManager->Add(-1, myLayer3));
    EXPECT_TRUE(m_ViewManager->Add(-1, myLayer2));
    EXPECT_TRUE(m_ViewManager->Add(-1, myLayer1));

    // Moving code
    wxString myJpegName = m_ViewManager->GetRenderer(0)->GetLayer()->GetDisplayName().GetFullName();
    // wxLogMessage (myJpegName + " - " + g_TestFileJPEG);
    EXPECT_TRUE(myJpegName == g_TestFileJPEG);
    EXPECT_TRUE(m_ViewManager->Move(2, 0));
    EXPECT_TRUE(m_ViewManager->GetRenderer(0)->GetLayer()->GetDisplayName().GetFullName() == g_TestFileSHP);
    EXPECT_TRUE(m_ViewManager->Move(0, 2));
    EXPECT_TRUE(m_ViewManager->GetRenderer(0)->GetLayer()->GetDisplayName().GetFullName() == g_TestFileJPEG);
}

TEST_F(ViewerLayerManager, WithoutTocAndDisplay) {
    // the fixture manager has no TOC and no display: these calls used to dereference null pointers
    ASSERT_TRUE(m_ViewManager->GetDisplay() == nullptr);
    EXPECT_TRUE(m_LayerManager->Open(wxFileName(g_TestPath, g_TestFileSHP)));
    vrLayer* myLayer = m_LayerManager->GetLayer(wxFileName(g_TestPath, g_TestFileSHP));
    ASSERT_TRUE(myLayer != nullptr);

    m_ViewManager->FreezeBegin();
    EXPECT_TRUE(m_ViewManager->Add(-1, myLayer));
    m_ViewManager->FreezeEnd();
    EXPECT_EQ(m_ViewManager->GetCount(), 1);

    m_ViewManager->Reload();
    m_ViewManager->ZoomToFit();
    m_ViewManager->InitializeExtent(vrRealRect(0, 10, 10, -10));
    EXPECT_FALSE(m_ViewManager->Zoom(vrRealRect(0, 10, 10, -10)));
    EXPECT_FALSE(m_ViewManager->ZoomOut(vrRealRect(0, 10, 10, -10)));
    EXPECT_EQ(m_ViewManager->Select(wxRect(0, 0, 10, 10)), wxNOT_FOUND);
}

// Warning displayed when the coordinate systems are different
class ViewerLayerManagerSRS : public ::testing::Test {
  protected:
    class LogCounter : public wxLog {
      public:
        wxArrayString m_warnings;

      protected:
        void DoLogRecord(wxLogLevel level, const wxString& msg, const wxLogRecordInfo& info) override {
            if (level == wxLOG_Warning) {
                m_warnings.Add(msg);
            }
        }
    };

    vrLayerManager* m_LayerManager = nullptr;
    vrViewerLayerManager* m_ViewManager = nullptr;  // deleted by m_LayerManager
    LogCounter* m_Log = nullptr;
    wxLog* m_OldLog = nullptr;
    wxArrayString m_Files;

    void SetUp() override {
        m_Log = new LogCounter();
        m_OldLog = wxLog::SetActiveTarget(m_Log);
        m_LayerManager = new vrLayerManager();
        m_ViewManager = new vrViewerLayerManager(m_LayerManager, nullptr, nullptr);
    }

    void TearDown() override {
        delete m_LayerManager;
        for (const wxString& file : m_Files) {
            wxRemoveFile(file);
        }
        delete wxLog::SetActiveTarget(m_OldLog);
    }

    // srs: any definition supported by OGRSpatialReference::SetFromUserInput(), or empty. Returns the warnings count.
    size_t AddRaster(const wxString& name, const wxString& srs) {
        const wxFileName file(UNIT_TESTING_PATH_OUTPUT, "srs_" + name);
        m_Files.Add(file.GetFullPath());
        {
            GDALDatasetUniquePtr dataset(GetGDALDriverManager()->GetDriverByName("GTiff")->Create(
                file.GetFullPath().utf8_str(), 5, 5, 1, GDT_Float32, nullptr));
            double gt[6] = {0, 1, 0, 0, 0, -1};
            dataset->SetGeoTransform(gt);
            if (!srs.IsEmpty()) {
                OGRSpatialReference reference;
                EXPECT_EQ(reference.SetFromUserInput(srs.utf8_str()), OGRERR_NONE);
                EXPECT_EQ(dataset->SetSpatialRef(&reference), CE_None);
            }
        }
        EXPECT_TRUE(m_LayerManager->Open(file));
        EXPECT_TRUE(m_ViewManager->Add(-1, m_LayerManager->GetLayer(file)));
        return m_Log->m_warnings.GetCount();
    }
};

TEST_F(ViewerLayerManagerSRS, Different) {
    EXPECT_EQ(AddRaster("lv95.tif", "EPSG:2056"), 0u);
    ASSERT_EQ(AddRaster("lv03.tif", "EPSG:21781"), 1u);
    for (const char* text : {"srs_lv95.tif", "CH1903+ / LV95", "srs_lv03.tif", "CH1903 / LV03"}) {
        EXPECT_TRUE(m_Log->m_warnings[0].Contains(text)) << m_Log->m_warnings[0];
    }
    // same coordinate systems as one of the layers: no new warning
    EXPECT_EQ(AddRaster("lv95_2.tif", "EPSG:2056"), 1u);
    EXPECT_EQ(AddRaster("lv03_2.tif", "EPSG:21781"), 1u);
    EXPECT_EQ(AddRaster("wgs84.tif", "EPSG:4326"), 2u);
}

TEST_F(ViewerLayerManagerSRS, SameOrUnknown) {
    EXPECT_EQ(AddRaster("unknown.tif", ""), 0u);
    EXPECT_EQ(AddRaster("lv95.tif", "EPSG:2056"), 0u);
    EXPECT_EQ(AddRaster("unknown2.tif", ""), 0u);
    EXPECT_EQ(AddRaster("lv95_height.tif", "EPSG:2056+5728"), 0u) << m_Log->m_warnings.Last();
}

// The .prj files written by ArcGIS use other names for the same coordinate system
TEST_F(ViewerLayerManagerSRS, SameInShapefile) {
    OGRSpatialReference srs;
    ASSERT_EQ(srs.importFromEPSG(2056), OGRERR_NONE);
    char* wkt = nullptr;
    const char* const options[] = {"FORMAT=WKT1_ESRI", nullptr};
    ASSERT_EQ(srs.exportToWkt(&wkt, options), OGRERR_NONE);
    const wxString esri = wxString::FromUTF8(wkt);
    CPLFree(wkt);
    ASSERT_TRUE(esri.Contains("CH1903+_LV95")) << esri;
    EXPECT_EQ(AddRaster("lv95.tif", "EPSG:2056"), 0u);

    const wxFileName file(UNIT_TESTING_PATH_OUTPUT, "srs_points.shp");
    {
        vrLayerVectorOGR layer;
        ASSERT_TRUE(layer.Create(file, wkbPoint));
        OGRPoint point(2600000, 1200000);
        layer.AddFeature(&point);
    }
    for (const char* ext : {"shp", "shx", "dbf", "prj"}) {
        wxFileName other(file);
        other.SetExt(ext);
        m_Files.Add(other.GetFullPath());
    }
    wxFile prj(m_Files.Last(), wxFile::write);
    ASSERT_TRUE(prj.Write(esri));
    prj.Close();
    ASSERT_TRUE(m_LayerManager->Open(file));
    vrLayer* layer = m_LayerManager->GetLayer(file);
    EXPECT_FALSE(layer->GetSpatialRef().IsEmpty());
    EXPECT_TRUE(m_ViewManager->Add(-1, layer));
    EXPECT_EQ(m_Log->m_warnings.GetCount(), 0u) << m_Log->m_warnings.Last();
}
