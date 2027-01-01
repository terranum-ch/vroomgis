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

#include <memory>
#include <tuple>
#include <vector>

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

TEST_F(ViewerTOCTree, AddLayerWithGroups) {
    // tree: G(0, 1), 2
    ASSERT_TRUE(m_toc->AddGroup("G"));
    Drag(ItemOf(m_renderers[0]), GroupItem("G"));
    Drag(ItemOf(m_renderers[1]), GroupItem("G"));
    Drag(ItemOf(m_renderers[2]), GroupItem("G"));
    m_toc->_MoveToEnd(ItemOf(m_renderers[2]));
    ASSERT_EQ(TreeRenderers(), ManagerRenderers());

    // whatever the position, the tree and the drawing order must match
    vrLayer* myLayer = m_renderers[0]->GetLayer();
    for (int myPos : {-1, 0, 1, 2, 3, 5, 100}) {
        ASSERT_TRUE(m_viewerManager->Add(myPos, myLayer));
        EXPECT_EQ(TreeRenderers(), ManagerRenderers()) << "position " << myPos;
    }
}

TEST_F(ViewerTOCTree, AddLayerAtEndWithoutLog) {
    // the next layer doesn't exist: it must not be searched (GetRenderer() logs an error when out of bounds)
    wxLogBuffer* myLog = new wxLogBuffer();
    wxLog* myOldLog = wxLog::SetActiveTarget(myLog);
    bool myAdded = m_viewerManager->Add(m_viewerManager->GetCount(), m_renderers[0]->GetLayer());
    wxString myMessages = myLog->GetBuffer();
    wxLog::SetActiveTarget(myOldLog);
    delete myLog;
    EXPECT_TRUE(myAdded);
    EXPECT_EQ(myMessages, wxString());
    EXPECT_EQ(TreeRenderers(), ManagerRenderers());
}

TEST_F(ViewerTOCTree, AddLayerBeforeGroup) {
    // tree: 2, G(0, 1). A layer added before the first layer of the group isn't added into the group
    ASSERT_TRUE(m_toc->AddGroup("G"));
    Drag(ItemOf(m_renderers[0]), GroupItem("G"));
    Drag(ItemOf(m_renderers[1]), GroupItem("G"));
    ASSERT_TRUE(m_viewerManager->Add(1, m_renderers[0]->GetLayer()));
    EXPECT_EQ(m_toc->m_tree->GetItemParent(ItemOf(m_viewerManager->GetRenderer(1))), m_toc->m_rootNode);
    EXPECT_EQ(TreeRenderers(), ManagerRenderers());
}

TEST_F(ViewerTOCTree, MoveOutOfGroup) {
    ASSERT_TRUE(m_toc->AddGroup("G"));
    for (vrRenderer* myRenderer : m_renderers) {
        Drag(ItemOf(myRenderer), GroupItem("G"));
    }
    m_toc->_MoveToEnd(ItemOf(m_renderers[0]));
    EXPECT_EQ(m_toc->m_tree->GetItemParent(ItemOf(m_renderers[0])), m_toc->m_rootNode);
    std::vector<vrRenderer*> myExpected = {m_renderers[1], m_renderers[2], m_renderers[0]};
    EXPECT_EQ(TreeRenderers(), myExpected);
    EXPECT_EQ(ManagerRenderers(), myExpected);
}

TEST_F(ViewerTOCTree, RemoveGroupKeepsLayers) {
    // tree: 2, G(0, H(1))
    ASSERT_TRUE(m_toc->AddGroup("G"));
    ASSERT_TRUE(m_toc->AddGroup("H"));
    Drag(ItemOf(m_renderers[0]), GroupItem("G"));
    Drag(ItemOf(m_renderers[1]), GroupItem("H"));
    Drag(GroupItem("H"), GroupItem("G"));
    std::vector<vrRenderer*> myExpected = ManagerRenderers();

    m_toc->m_tree->SelectItem(GroupItem("G"));
    wxCommandEvent myEvent;
    m_toc->OnRemoveGroup(myEvent);
    EXPECT_FALSE(GroupItem("G").IsOk());
    ASSERT_TRUE(GroupItem("H").IsOk());
    EXPECT_EQ(m_toc->m_tree->GetItemParent(GroupItem("H")), m_toc->m_rootNode);
    EXPECT_EQ(m_toc->m_tree->GetItemParent(ItemOf(m_renderers[1])), GroupItem("H"));
    EXPECT_EQ(TreeRenderers(), myExpected);
    EXPECT_EQ(ManagerRenderers(), myExpected);

    // a layer isn't a group: nothing happens
    m_toc->m_tree->SelectItem(ItemOf(m_renderers[0]));
    m_toc->OnRemoveGroup(myEvent);
    EXPECT_EQ(TreeRenderers(), myExpected);
}

TEST_F(ViewerTOCTree, ClearGroups) {
    // tree: 2, G(H(1), 0), E()
    ASSERT_TRUE(m_toc->AddGroup("G"));
    ASSERT_TRUE(m_toc->AddGroup("H"));
    ASSERT_TRUE(m_toc->AddGroup("E"));
    Drag(ItemOf(m_renderers[1]), GroupItem("H"));
    Drag(GroupItem("H"), GroupItem("G"));
    Drag(ItemOf(m_renderers[0]), GroupItem("G"));
    m_renderers[1]->SetVisible(false);
    std::vector<vrRenderer*> myExpected = ManagerRenderers();

    m_toc->ClearGroups();
    EXPECT_EQ(AllItems().GetCount(), 3u);
    EXPECT_EQ(TreeRenderers(), myExpected);
    EXPECT_FALSE(m_toc->_IsVisible(ItemOf(m_renderers[1])));
}

TEST_F(ViewerTOCTree, StructureRoundTrip) {
    // tree: 2, G(H(1), 0), E()
    ASSERT_TRUE(m_toc->AddGroup("G"));
    ASSERT_TRUE(m_toc->AddGroup("H"));
    ASSERT_TRUE(m_toc->AddGroup("E"));
    Drag(ItemOf(m_renderers[1]), GroupItem("H"));
    Drag(GroupItem("H"), GroupItem("G"));
    Drag(ItemOf(m_renderers[0]), GroupItem("G"));
    m_toc->_SetVisible(GroupItem("H"), false);
    m_toc->_SetVisible(ItemOf(m_renderers[1]), false);
    m_toc->m_tree->Expand(GroupItem("G"));
    std::vector<vrRenderer*> myExpected = ManagerRenderers();

    std::vector<vrViewerTOCNode> myStructure = m_toc->GetStructure();
    ASSERT_EQ(myStructure.size(), 3u);
    EXPECT_EQ(myStructure[0].m_renderer, m_renderers[2]);
    ASSERT_EQ(myStructure[1].m_children.size(), 2u);
    EXPECT_EQ(myStructure[1].m_name, "G");
    EXPECT_TRUE(myStructure[1].m_expanded);

    // same layers in another order: SetStructure restores the groups and the drawing order
    m_toc->ClearGroups();
    Drag(ItemOf(m_renderers[0]), ItemOf(m_renderers[2]));
    ASSERT_NE(ManagerRenderers(), myExpected);
    m_toc->SetStructure(myStructure);
    EXPECT_FALSE(m_toc->IsFreezed());
    EXPECT_EQ(TreeRenderers(), myExpected);
    EXPECT_EQ(ManagerRenderers(), myExpected);
    EXPECT_EQ(m_toc->m_tree->GetItemParent(GroupItem("H")), GroupItem("G"));
    EXPECT_EQ(m_toc->m_tree->GetItemParent(ItemOf(m_renderers[1])), GroupItem("H"));
    EXPECT_TRUE(m_toc->m_tree->IsExpanded(GroupItem("G")));
    EXPECT_FALSE(m_toc->_IsVisible(GroupItem("H")));
    EXPECT_FALSE(m_toc->_IsVisible(ItemOf(m_renderers[1])));
    EXPECT_TRUE(GroupItem("E").IsOk());
}

TEST_F(ViewerTOCTree, StructureIncomplete) {
    // the third layer appears twice, an unknown renderer is present and two layers are missing
    vrRenderer* myUnknown = reinterpret_cast<vrRenderer*>(this);  // never dereferenced
    vrViewerTOCNode myGroup;
    myGroup.m_itemType = vrTREEDATA_TYPE_GROUP;
    myGroup.m_name = "G";
    for (vrRenderer* myRenderer : {m_renderers[2], myUnknown, m_renderers[2]}) {
        vrViewerTOCNode myNode;
        myNode.m_itemType = vrTREEDATA_TYPE_LAYER;
        myNode.m_renderer = myRenderer;
        myGroup.m_children.push_back(myNode);
    }

    // already frozen, as when a project is loaded
    m_viewerManager->FreezeBegin();
    m_toc->SetStructure({myGroup});
    m_viewerManager->FreezeEnd();
    std::vector<vrRenderer*> myExpected = {m_renderers[2], m_renderers[0], m_renderers[1]};
    EXPECT_EQ(TreeRenderers(), myExpected);
    EXPECT_EQ(ManagerRenderers(), myExpected);
}

TEST_F(ViewerTOCTree, LayerImages) {
    ASSERT_TRUE(m_toc->AddGroup("G"));
    EXPECT_EQ(m_toc->m_tree->GetItemImage(GroupItem("G")), vrVIEWERTOC_IMAGE_GROUP);
    EXPECT_EQ(m_toc->m_tree->GetItemImage(ItemOf(m_renderers[0])), vrVIEWERTOC_IMAGE_POINT);

    std::vector<std::pair<OGRwkbGeometryType, int>> myTypes = {{wkbMultiPoint, vrVIEWERTOC_IMAGE_POINT},
                                                               {wkbLineString25D, vrVIEWERTOC_IMAGE_LINE},
                                                               {wkbMultiLineString, vrVIEWERTOC_IMAGE_LINE},
                                                               {wkbPolygon, vrVIEWERTOC_IMAGE_POLYGON},
                                                               {wkbMultiPolygon25D, vrVIEWERTOC_IMAGE_POLYGON}};
    vrLayerVector* myLayer = static_cast<vrLayerVector*>(m_renderers[0]->GetLayer());
    for (const auto& myType : myTypes) {
        myLayer->m_geometryType = myType.first;
        EXPECT_EQ(m_toc->GetLayerImage(m_renderers[0]), myType.second) << myType.first;
    }

    // rasters: elevations (float) and image (3 bands, 8 bits)
    std::vector<std::tuple<wxString, int, GDALDataType, int>> myRasters = {
        {"toc_dem.tif", 1, GDT_Float32, vrVIEWERTOC_IMAGE_ELEVATION},
        {"toc_grey.tif", 1, GDT_Byte, vrVIEWERTOC_IMAGE_RASTER},
        {"toc_rgb.tif", 3, GDT_Byte, vrVIEWERTOC_IMAGE_RASTER}};
    for (const auto& myRaster : myRasters) {
        wxFileName myFile(GetTestOutputDir(), std::get<0>(myRaster));
        GDALDriver* myDriver = GetGDALDriverManager()->GetDriverByName("GTiff");
        GDALDataset* myData = myDriver->Create(myFile.GetFullPath().mb_str(wxConvUTF8), 4, 4, std::get<1>(myRaster),
                                               std::get<2>(myRaster), nullptr);
        ASSERT_TRUE(myData != nullptr);
        GDALClose(myData);
        ASSERT_TRUE(m_layerManager->Open(myFile));
        ASSERT_TRUE(m_viewerManager->Add(-1, m_layerManager->GetLayer(myFile)));
        EXPECT_EQ(m_toc->m_tree->GetItemImage(ItemOf(m_viewerManager->GetRenderer(0))), std::get<3>(myRaster))
            << std::get<0>(myRaster);
    }
}

// The server isn't contacted when the XML file is opened
TEST_F(ViewerTOCTree, LayerImageWMS) {
    const wxFileName myFile(GetTestOutputDir(), "toc_wms.xml");
    {
        wxFile myXML(myFile.GetFullPath(), wxFile::write);
        ASSERT_TRUE(myXML.Write(
            "<GDAL_WMS><Service name=\"WMS\"><Version>1.3.0</Version><ServerUrl>http://localhost/?</ServerUrl>"
            "<Layers>test</Layers><CRS>EPSG:2056</CRS><ImageFormat>image/jpeg</ImageFormat></Service>"
            "<DataWindow><UpperLeftX>2480000</UpperLeftX><UpperLeftY>1300000</UpperLeftY>"
            "<LowerRightX>2840000</LowerRightX><LowerRightY>1070000</LowerRightY>"
            "<SizeX>36000</SizeX><SizeY>23000</SizeY></DataWindow><BandsCount>3</BandsCount></GDAL_WMS>"));
    }
    ASSERT_TRUE(m_layerManager->Open(myFile));
    ASSERT_TRUE(m_viewerManager->Add(-1, m_layerManager->GetLayer(myFile)));
    EXPECT_EQ(m_toc->m_tree->GetItemImage(ItemOf(m_viewerManager->GetRenderer(0))), vrVIEWERTOC_IMAGE_WMS);
}

TEST_F(ViewerTOCTree, StateAndImageKeptWhenMoved) {
    ASSERT_TRUE(m_toc->AddGroup("G"));
    m_toc->_SetVisible(ItemOf(m_renderers[0]), false);
    m_toc->_SetVisible(GroupItem("G"), false);
    Drag(ItemOf(m_renderers[0]), GroupItem("G"));  // copied into the group
    Drag(ItemOf(m_renderers[1]), GroupItem("G"));  // visible layer in a hidden group
    Drag(GroupItem("G"), ItemOf(m_renderers[2]));  // group moved with its content
    EXPECT_FALSE(m_toc->_IsVisible(GroupItem("G")));
    EXPECT_FALSE(m_toc->_IsVisible(ItemOf(m_renderers[0])));
    EXPECT_TRUE(m_toc->_IsVisible(ItemOf(m_renderers[1])));
    EXPECT_TRUE(m_toc->_IsVisible(ItemOf(m_renderers[2])));
    EXPECT_EQ(m_toc->m_tree->GetItemImage(GroupItem("G")), vrVIEWERTOC_IMAGE_GROUP);
    EXPECT_EQ(m_toc->m_tree->GetItemImage(ItemOf(m_renderers[0])), vrVIEWERTOC_IMAGE_POINT);
}

TEST_F(ViewerTOCTree, HiddenGroupKeepsLayersState) {
    // tree: 2, G(H(1), 0) with 0 unchecked
    ASSERT_TRUE(m_toc->AddGroup("G"));
    ASSERT_TRUE(m_toc->AddGroup("H"));
    Drag(ItemOf(m_renderers[1]), GroupItem("H"));
    Drag(GroupItem("H"), GroupItem("G"));
    Drag(ItemOf(m_renderers[0]), GroupItem("G"));
    m_toc->_SetVisible(ItemOf(m_renderers[0]), false);

    auto CheckBoxesUnchanged = [&]() {
        EXPECT_FALSE(m_renderers[0]->GetVisible());
        EXPECT_FALSE(m_toc->_IsVisible(ItemOf(m_renderers[0])));
        EXPECT_TRUE(m_renderers[1]->GetVisible());
        EXPECT_TRUE(m_toc->_IsVisible(ItemOf(m_renderers[1])));
        EXPECT_TRUE(m_toc->_IsVisible(GroupItem("H")));
    };

    m_toc->_SetVisible(GroupItem("G"), false);
    CheckBoxesUnchanged();
    EXPECT_FALSE(m_renderers[0]->IsDisplayed());
    EXPECT_FALSE(m_renderers[1]->IsDisplayed());  // hidden by G, through H
    EXPECT_TRUE(m_renderers[2]->IsDisplayed());

    // a layer checked in a hidden group stays hidden
    m_toc->_SetVisible(ItemOf(m_renderers[0]), true);
    EXPECT_FALSE(m_renderers[0]->IsDisplayed());
    m_toc->_SetVisible(ItemOf(m_renderers[0]), false);

    m_toc->_SetVisible(GroupItem("G"), true);
    CheckBoxesUnchanged();
    EXPECT_FALSE(m_renderers[0]->IsDisplayed());
    EXPECT_TRUE(m_renderers[1]->IsDisplayed());
}

TEST_F(ViewerTOCTree, HiddenGroupContentChanges) {
    ASSERT_TRUE(m_toc->AddGroup("G"));
    m_toc->_SetVisible(GroupItem("G"), false);

    // moved into the hidden group (the last layer: the order doesn't change), then out of it
    Drag(ItemOf(m_renderers[2]), GroupItem("G"));
    EXPECT_FALSE(m_renderers[2]->IsDisplayed());
    m_toc->_MoveToEnd(ItemOf(m_renderers[2]));
    EXPECT_TRUE(m_renderers[2]->IsDisplayed());

    // added between two layers of the hidden group
    Drag(ItemOf(m_renderers[0]), GroupItem("G"));
    Drag(ItemOf(m_renderers[1]), GroupItem("G"));
    ASSERT_TRUE(m_viewerManager->Add(1, m_renderers[0]->GetLayer()));
    vrRenderer* myAdded = m_viewerManager->GetRenderer(1);
    ASSERT_EQ(m_toc->m_tree->GetItemParent(ItemOf(myAdded)), GroupItem("G"));
    EXPECT_TRUE(myAdded->GetVisible());
    EXPECT_FALSE(myAdded->IsDisplayed());

    // saved, removed and restored
    std::vector<vrViewerTOCNode> myStructure = m_toc->GetStructure();
    m_toc->ClearGroups();
    EXPECT_TRUE(m_renderers[0]->IsDisplayed());
    m_toc->SetStructure(myStructure);
    EXPECT_FALSE(m_renderers[0]->IsDisplayed());
    EXPECT_TRUE(m_renderers[0]->GetVisible());

    m_toc->m_tree->SelectItem(GroupItem("G"));
    wxCommandEvent myEvent;
    m_toc->OnRemoveGroup(myEvent);
    EXPECT_TRUE(m_renderers[0]->IsDisplayed());
}

TEST_F(ViewerTOCTree, AddLayerImage) {
    int myFirst = m_toc->AddLayerImage(wxBitmapBundle::FromBitmap(wxBitmap(16, 16)));
    EXPECT_EQ(myFirst, vrVIEWERTOC_IMAGE_WMS + 1);
    EXPECT_EQ(m_toc->AddLayerImage(wxBitmapBundle::FromBitmap(wxBitmap(16, 16))), myFirst + 1);
}

TEST_F(ViewerTOCTree, GroupMenu) {
    std::unique_ptr<wxMenu> myMenu(m_toc->CreateGroupContextualMenu(true));
    EXPECT_TRUE(myMenu->FindItem(vrID_POPUP_GROUP_REMOVE) == nullptr);
    EXPECT_TRUE(myMenu->FindItem(vrID_POPUP_TRANSPARENCY) != nullptr);

    m_toc->SetUseGroupMenu(true);
    myMenu.reset(m_toc->CreateGroupContextualMenu(true));
    EXPECT_TRUE(myMenu->FindItem(vrID_POPUP_GROUP_RENAME) != nullptr);
    EXPECT_TRUE(myMenu->FindItem(vrID_POPUP_GROUP_REMOVE) != nullptr);

    myMenu.reset(m_toc->CreateGroupContextualMenu(false));
    EXPECT_TRUE(myMenu->FindItem(vrID_POPUP_GROUP_ADD) != nullptr);
    EXPECT_TRUE(myMenu->FindItem(vrID_POPUP_GROUP_REMOVE) == nullptr);
}

// The display and the TOC control are child windows: they may be destroyed with their parent before the layer
// manager (which used to delete them a second time).
TEST(ViewerTeardown, ParentWindowDestroyedFirst) {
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
