/***************************************************************************
 test_vrviewertoc.cpp
 Testing the tree TOC
 -------------------
 copyright            : (C) 2026 CREALP Lucien Schreiber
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

// test_param.h first: it makes private members accessible
#include "test_param.h"
// clang-format off
#include "vrlayermanager.h"
#include "vrlayervector.h"
#include "vrrenderer.h"
#include "vrviewerdisplay.h"
#include "vrviewerlayermanager.h"
#include "vrviewertoc.h"
// clang-format on

// Tree TOC with three shapefiles: "a/dup.shp", "b/dup.shp" (same display name) and "a/other.shp".
class ViewerTOCTree : public ::testing::Test {
  protected:
    wxFrame* m_frame = nullptr;
    vrLayerManager* m_layerManager = nullptr;
    vrViewerLayerManager* m_viewerManager = nullptr;
    vrViewerTOCTree* m_toc = nullptr;
    wxArrayString m_files;
    vrRenderer* m_renderers[3] = {nullptr, nullptr, nullptr};

    void SetUp() override {
#ifdef __WXGTK__
        // the test program doesn't initialise GTK (see test_setup.cpp): no window can be created
        GTEST_SKIP() << "Needs a GUI toolkit initialised";
#endif
        GDALAllRegister();
        CreateShapefile(wxFileName(GetTestOutputDir() + "/toc_a", "dup.shp"));
        CreateShapefile(wxFileName(GetTestOutputDir() + "/toc_b", "dup.shp"));
        CreateShapefile(wxFileName(GetTestOutputDir() + "/toc_a", "other.shp"));

        m_frame = new wxFrame(nullptr, wxID_ANY, "TOC test");
        m_toc = new vrViewerTOCTree(m_frame, wxID_ANY);
        m_layerManager = new vrLayerManager();
        // deleted by the layer manager, deletes the TOC
        m_viewerManager = new vrViewerLayerManager(m_layerManager, nullptr, nullptr, m_toc);

        for (unsigned int i = 0; i < m_files.GetCount(); i++) {
            ASSERT_TRUE(m_layerManager->Open(wxFileName(m_files[i])));
            vrLayer* myLayer = m_layerManager->GetLayer(wxFileName(m_files[i]));
            ASSERT_TRUE(myLayer != nullptr);
            // appended at the end
            ASSERT_TRUE(m_viewerManager->Add(m_viewerManager->GetCount(), myLayer));
            m_renderers[i] = m_viewerManager->GetRenderer(i);
        }
        ASSERT_EQ(m_viewerManager->GetCount(), 3);
    }

    void TearDown() override {
        wxDELETE(m_layerManager);
        if (m_frame != nullptr) {
            m_frame->Destroy();
        }
        GDALDriver* myDriver = GetGDALDriverManager()->GetDriverByName("ESRI Shapefile");
        for (unsigned int i = 0; i < m_files.GetCount(); i++) {
            myDriver->Delete(m_files[i].mb_str(wxConvUTF8));
        }
    }

    void CreateShapefile(const wxFileName& filename) {
        wxFileName::Mkdir(filename.GetPath(), wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL);
        GDALDriver* myDriver = GetGDALDriverManager()->GetDriverByName("ESRI Shapefile");
        if (filename.Exists()) {
            myDriver->Delete(filename.GetFullPath().mb_str(wxConvUTF8));
        }
        vrLayerVectorOGR myLayer;
        ASSERT_TRUE(myLayer.Create(filename, wkbPoint));
        OGRPoint myPoint(5, 5);
        myLayer.AddFeature(&myPoint);
        m_files.Add(filename.GetFullPath());
    }

    // all tree items in tree order (groups content included)
    wxArrayTreeItemIds AllItems() {
        wxArrayTreeItemIds myItems;
        m_toc->_FillTreeList(m_toc->m_rootNode, myItems);
        return myItems;
    }

    // renderers of the layer items, in tree order
    std::vector<vrRenderer*> TreeRenderers() {
        std::vector<vrRenderer*> myRenderers;
        wxArrayTreeItemIds myItems = AllItems();
        for (unsigned int i = 0; i < myItems.GetCount(); i++) {
            vrViewerTOCTreeData* myData = (vrViewerTOCTreeData*)m_toc->m_tree->GetItemData(myItems[i]);
            if (myData->m_itemType == vrTREEDATA_TYPE_LAYER) {
                myRenderers.push_back(myData->m_renderer);
            }
        }
        return myRenderers;
    }

    std::vector<vrRenderer*> ManagerRenderers() {
        std::vector<vrRenderer*> myRenderers;
        for (int i = 0; i < m_viewerManager->GetCount(); i++) {
            myRenderers.push_back(m_viewerManager->GetRenderer(i));
        }
        return myRenderers;
    }

    wxTreeItemId ItemOf(vrRenderer* renderer) {
        return m_toc->_RendererToTree(m_toc->m_rootNode, renderer);
    }

    wxTreeItemId GroupItem(const wxString& name) {
        return m_toc->_IndexToTree(m_toc->m_rootNode, name, vrTREEDATA_TYPE_GROUP);
    }

    void Drag(wxTreeItemId from, wxTreeItemId to) {
        m_toc->m_dragItemID = from;
        wxTreeEvent myEvent(wxEVT_TREE_END_DRAG, m_toc->m_tree, to);
        m_toc->OnDragStop(myEvent);
    }
};

TEST_F(ViewerTOCTree, LayersWithSameName) {
    wxArrayTreeItemIds myItems = AllItems();
    ASSERT_EQ(myItems.GetCount(), 3u);
    EXPECT_EQ(m_toc->m_tree->GetItemText(myItems[0]), m_toc->m_tree->GetItemText(myItems[1]));

    // each item gives its own layer (the second "dup.shp" used to give the first one)
    for (unsigned int i = 0; i < 3; i++) {
        EXPECT_EQ(m_toc->_TreeToIndex(myItems[i], vrTREEDATA_TYPE_LAYER), (int)i);
    }

    // hiding the second "dup.shp" hides it, not the first one
    m_toc->_SetVisible(myItems[1], false);
    EXPECT_TRUE(m_renderers[0]->GetVisible());
    EXPECT_FALSE(m_renderers[1]->GetVisible());

    // removing the second "dup.shp" removes its item
    ASSERT_TRUE(m_viewerManager->Remove(m_renderers[1]));
    std::vector<vrRenderer*> myExpected = {m_renderers[0], m_renderers[2]};
    EXPECT_EQ(TreeRenderers(), myExpected);
}

TEST_F(ViewerTOCTree, DragLayerDown) {
    // drop the first layer on the third one: it is inserted before it (used to assert in Move())
    Drag(ItemOf(m_renderers[0]), ItemOf(m_renderers[2]));
    std::vector<vrRenderer*> myExpected = {m_renderers[1], m_renderers[0], m_renderers[2]};
    EXPECT_EQ(TreeRenderers(), myExpected);
    EXPECT_EQ(ManagerRenderers(), myExpected);
}

TEST_F(ViewerTOCTree, DragLayerUp) {
    Drag(ItemOf(m_renderers[2]), ItemOf(m_renderers[0]));
    std::vector<vrRenderer*> myExpected = {m_renderers[2], m_renderers[0], m_renderers[1]};
    EXPECT_EQ(TreeRenderers(), myExpected);
    EXPECT_EQ(ManagerRenderers(), myExpected);
}

TEST_F(ViewerTOCTree, DragLayerIntoGroup) {
    ASSERT_TRUE(m_toc->AddGroup("G"));
    // drop the first layer into the group, appended at the end of the tree: the drawing order follows (it used to
    // stay unchanged)
    Drag(ItemOf(m_renderers[0]), GroupItem("G"));
    std::vector<vrRenderer*> myExpected = {m_renderers[1], m_renderers[2], m_renderers[0]};
    EXPECT_EQ(TreeRenderers(), myExpected);
    EXPECT_EQ(ManagerRenderers(), myExpected);
}

TEST_F(ViewerTOCTree, DragGroupOnLayerKeepsContent) {
    ASSERT_TRUE(m_toc->AddGroup("G"));
    Drag(ItemOf(m_renderers[2]), GroupItem("G"));
    // move the group (with the third layer) before the first layer: its content used to be lost
    Drag(GroupItem("G"), ItemOf(m_renderers[0]));
    std::vector<vrRenderer*> myExpected = {m_renderers[2], m_renderers[0], m_renderers[1]};
    EXPECT_EQ(TreeRenderers(), myExpected);
    EXPECT_EQ(ManagerRenderers(), myExpected);
}

TEST_F(ViewerTOCTree, DragGroupIntoItsContent) {
    ASSERT_TRUE(m_toc->AddGroup("G"));
    ASSERT_TRUE(m_toc->AddGroup("H"));
    Drag(ItemOf(m_renderers[0]), GroupItem("G"));
    Drag(GroupItem("H"), GroupItem("G"));  // H inside G
    wxTreeItemId myH = GroupItem("H");
    ASSERT_TRUE(myH.IsOk());
    ASSERT_EQ(m_toc->m_tree->GetItemParent(myH), GroupItem("G"));
    size_t myCount = AllItems().GetCount();

    // dropping G into H (its own content) is refused: G used to be copied into itself, then deleted
    Drag(GroupItem("G"), myH);
    EXPECT_EQ(AllItems().GetCount(), myCount);
    EXPECT_TRUE(GroupItem("G").IsOk());
    EXPECT_EQ(TreeRenderers().size(), 3u);
}

// The display and the TOC control are child windows: they may be destroyed with their parent before the layer
// manager (which used to delete them a second time).
TEST(ViewerTeardown, ParentWindowDestroyedFirst) {
#ifdef __WXGTK__
    GTEST_SKIP() << "Needs a GUI toolkit initialised";
#endif
    wxFrame* myFrame = new wxFrame(nullptr, wxID_ANY, "teardown");
    vrViewerDisplay* myDisplay = new vrViewerDisplay(myFrame);
    vrViewerTOCTree* myToc = new vrViewerTOCTree(myFrame, wxID_ANY);
    vrLayerManager* myManager = new vrLayerManager();
    vrViewerLayerManager* myViewer = new vrViewerLayerManager(myManager, nullptr, myDisplay, myToc);
    ASSERT_TRUE(myViewer->GetDisplay() == myDisplay);

    delete myFrame;  // destroys the display and the tree control
    EXPECT_TRUE(myViewer->GetDisplay() == nullptr);
    EXPECT_TRUE(myToc->GetControl() == nullptr);
    delete myManager;  // deletes the viewer manager and the TOC
}
