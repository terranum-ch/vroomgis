/***************************************************************************
 vrviewertoc.cpp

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
#include "vrviewertoc.h"

#include <wx/colordlg.h>  // colour dialog
#include <wx/numdlg.h>    // number entry dialog

#include <algorithm>

#include "dialogs/vrlayerinfo_dlg.h"
#include "vrbitmaps.h"
#include "vrevent.h"
#include "vrlayer.h"
#include "vrlayerinfo.h"
#include "vrlayerraster.h"
#include "vrlayervector.h"
#include "vrlayervectorc2p.h"
#include "vrrender.h"
#include "vrrendervectorc2p.h"
#include "vrviewerlayermanager.h"

wxMenu* vrViewerTOC::CreateContextualMenu(vrRenderer* renderer, bool usegroup) {
    wxMenu* myPopMenu = new wxMenu();
    if (usegroup) {
        myPopMenu->Append(vrID_POPUP_GROUP_ADD, _("Add Group"));
        myPopMenu->AppendSeparator();
    }

    myPopMenu->Append(vrID_POPUP_TRANSPARENCY, _("Set Transparency..."));
    myPopMenu->AppendSeparator();
    myPopMenu->Append(vrID_POPUP_PEN_COLOR, _("Set Pen color..."));
    myPopMenu->Append(vrID_POPUP_DRAWING_WIDTH, _("Set Pen width..."));
    myPopMenu->AppendSeparator();
    wxMenu* myBrushMenu = new wxMenu();
    myBrushMenu->Append(vrID_POPUP_BRUSH_COLOR, _("Set Brush color..."));
    myBrushMenu->AppendSeparator();
    myBrushMenu->AppendRadioItem(vrID_POPUP_BRUSH_SOLID, _("Solid Brush"));
    myBrushMenu->AppendRadioItem(vrID_POPUP_BRUSH_TRANSPARENT, _("Transparent Brush"));
    myBrushMenu->AppendRadioItem(vrID_POPUP_BRUSH_BDIAGONAL, _("Diagonal Brush"));
    myPopMenu->AppendSubMenu(myBrushMenu, _("Brush"));

    // disable all
    myPopMenu->Enable(vrID_POPUP_PEN_COLOR, false);
    myPopMenu->Enable(vrID_POPUP_DRAWING_WIDTH, false);
    myPopMenu->Enable(vrID_POPUP_BRUSH_COLOR, false);
    myPopMenu->Enable(vrID_POPUP_BRUSH_SOLID, false);
    myPopMenu->Enable(vrID_POPUP_BRUSH_TRANSPARENT, false);
    myPopMenu->Enable(vrID_POPUP_BRUSH_BDIAGONAL, false);

    if (renderer != nullptr) {
        switch (renderer->GetRender()->GetType()) {
            case vrRENDER_VECTOR:
                myPopMenu->Enable(vrID_POPUP_PEN_COLOR, true);
                myPopMenu->Enable(vrID_POPUP_DRAWING_WIDTH, true);
                {
                    vrLayerVector* myVLayer = (vrLayerVector*)renderer->GetLayer();
                    if (myVLayer->GetGeometryType() == wkbPolygon || myVLayer->GetGeometryType() == wkbPolygon25D ||
                        myVLayer->GetGeometryType() == wkbMultiPolygon ||
                        myVLayer->GetGeometryType() == wkbMultiPolygon25D) {
                        myPopMenu->Enable(vrID_POPUP_BRUSH_COLOR, true);
                        myPopMenu->Enable(vrID_POPUP_BRUSH_SOLID, true);
                        myPopMenu->Enable(vrID_POPUP_BRUSH_TRANSPARENT, true);
                        myPopMenu->Enable(vrID_POPUP_BRUSH_BDIAGONAL, true);

                        // check brush choice!
                        vrRenderVector* myRenderVector = (vrRenderVector*)renderer->GetRender();
                        wxBrushStyle myBrushStyle = myRenderVector->GetBrushStyle();
                        switch (myBrushStyle) {
                            case wxBRUSHSTYLE_SOLID:
                                myPopMenu->Check(vrID_POPUP_BRUSH_SOLID, true);
                                break;

                            case wxBRUSHSTYLE_TRANSPARENT:
                                myPopMenu->Check(vrID_POPUP_BRUSH_TRANSPARENT, true);
                                break;

                            case wxBRUSHSTYLE_BDIAGONAL_HATCH:
                                myPopMenu->Check(vrID_POPUP_BRUSH_BDIAGONAL, true);
                                break;

                            default:
                                // wxFAIL;
                                break;
                        }
                    }
                }
                break;

            case vrRENDER_VECTOR_C2P_DIPS:
                myPopMenu->Enable(vrID_POPUP_DRAWING_WIDTH, true);
                break;

            default:
                break;
        }
    }

    return myPopMenu;
}

void vrViewerTOC::AppendPropertiesMenu(wxMenu* menu) {
    menu->AppendSeparator();
    menu->Append(vrID_POPUP_PROPERTIES, _("Properties..."));
}

void vrViewerTOC::ShowProperties(int itemindex) {
    if (itemindex == wxNOT_FOUND) {
        wxLogError(_("Error getting selected layer!"));
        return;
    }
    wxASSERT(GetViewerLayerManager());
    vrRenderer* myRenderer = GetViewerLayerManager()->GetRenderer(itemindex);
    if (myRenderer == nullptr) {
        return;
    }
    vrLayerInfoDlg myDlg(wxGetTopLevelParent(GetControl()), *vrLayerInfo::Create(myRenderer->GetLayer()));
    myDlg.ShowModal();
}

void vrViewerTOC::SymbologyModified() {
    // do nothing but may be derived to implement behavior when operation was done on the control
}

void vrViewerTOC::ReloadData() {
    // ask for reloading data
    wxASSERT(m_viewerManager);
    m_viewerManager->Reload();
}

bool vrViewerTOC::SetColorPen(int itemindex) {
    if (itemindex == wxNOT_FOUND) {
        wxLogError(_("Error getting selected layer!"));
        return false;
    }

    wxASSERT(GetViewerLayerManager());
    vrRenderer* myRenderer = GetViewerLayerManager()->GetRenderer(itemindex);
    if (myRenderer == nullptr) {
        return false;
    }
    vrRenderVector* myRenderVector = (vrRenderVector*)myRenderer->GetRender();
    wxASSERT(myRenderVector);
    wxColourData myActualCol;
    myActualCol.SetColour(myRenderVector->GetColorPen());
    wxColourDialog myColDlg(GetControl(), &myActualCol);
    if (myColDlg.ShowModal() == wxID_OK) {
        myRenderVector->SetColorPen(myColDlg.GetColourData().GetColour());
        SymbologyModified();
        return true;
    }
    return false;
}

bool vrViewerTOC::SetWidth(int itemindex) {
    if (itemindex == wxNOT_FOUND) {
        wxLogError(_("Error getting selected layer!"));
        return false;
    }
    wxASSERT(GetViewerLayerManager());
    vrRenderer* myRenderer = GetViewerLayerManager()->GetRenderer(itemindex);
    if (myRenderer == nullptr) {
        return false;
    }
    vrRender* myRender = myRenderer->GetRender();
    wxASSERT(myRender);
    int mySize;
    if (myRender->GetType() == vrRENDER_VECTOR) {
        vrRenderVector* myRenderVector = (vrRenderVector*)myRender;
        mySize = myRenderVector->GetSize();
    } else if (myRender->GetType() == vrRENDER_VECTOR_C2P_DIPS) {
        vrRenderVectorC2PDips* myRenderDips = (vrRenderVectorC2PDips*)myRender;
        mySize = myRenderDips->GetSize();
    } else {
        wxFAIL;
        return false;
    }

    // get width value
    wxNumberEntryDialog myNumDlg(GetControl(), "Adjust the pen's width\nAllowed widths are between 0 and 50 pixels",
                                 "Width:", "Adjust pen's width", mySize, 1, 50);
    if (myNumDlg.ShowModal() != wxID_OK) {
        return false;
    }

    if (myRender->GetType() == vrRENDER_VECTOR) {
        vrRenderVector* myRenderVector = (vrRenderVector*)myRender;
        myRenderVector->SetSize(myNumDlg.GetValue());
    } else if (myRender->GetType() == vrRENDER_VECTOR_C2P_DIPS) {
        vrRenderVectorC2PDips* myRenderDips = (vrRenderVectorC2PDips*)myRender;
        myRenderDips->SetSize(myNumDlg.GetValue());
    } else {
        wxFAIL;
        return false;
    }
    SymbologyModified();
    return true;
}

bool vrViewerTOC::SetBrushStyle(int itemindex, int menuid) {
    if (itemindex == wxNOT_FOUND) {
        wxLogError(_("Error getting selected layer!"));
        return false;
    }
    wxASSERT(GetViewerLayerManager());

    vrRenderer* myRenderer = GetViewerLayerManager()->GetRenderer(itemindex);
    if (myRenderer == nullptr) {
        return false;
    }
    vrRenderVector* myRenderVector = (vrRenderVector*)myRenderer->GetRender();
    wxASSERT(myRenderVector);

    // displaying colour dialog
    wxBrushStyle myOldStyle = myRenderVector->GetBrushStyle();
    wxBrushStyle myStyle = wxBRUSHSTYLE_SOLID;
    switch (menuid) {
        case vrID_POPUP_BRUSH_SOLID:
            myStyle = wxBRUSHSTYLE_SOLID;
            break;

        case vrID_POPUP_BRUSH_TRANSPARENT:
            myStyle = wxBRUSHSTYLE_TRANSPARENT;
            break;

        case vrID_POPUP_BRUSH_BDIAGONAL:
            myStyle = wxBRUSHSTYLE_BDIAGONAL_HATCH;
            break;

        default:
            wxLogError(_("Brush style not supported: %d"), menuid);
            break;
    }
    myRenderVector->SetBrushStyle(myStyle);
    if (myOldStyle != myStyle) {
        SymbologyModified();
        return true;
    }
    return false;
}

bool vrViewerTOC::SetColorBrush(int itemindex) {
    if (itemindex == wxNOT_FOUND) {
        wxLogError(_("Error getting selected layer!"));
        return false;
    }
    wxASSERT(GetViewerLayerManager());
    vrRenderer* myRenderer = GetViewerLayerManager()->GetRenderer(itemindex);
    if (myRenderer == nullptr) {
        return false;
    }
    vrRenderVector* myRenderVector = (vrRenderVector*)myRenderer->GetRender();
    wxASSERT(myRenderVector);

    // displaying colour dialog
    wxColourData myActualCol;
    myActualCol.SetColour(myRenderVector->GetColorBrush());
    wxColourDialog myColDlg(GetControl(), &myActualCol);
    if (myColDlg.ShowModal() == wxID_OK) {
        myRenderVector->SetColorBrush(myColDlg.GetColourData().GetColour());
        SymbologyModified();
        return true;
    }
    return false;
}

vrViewerTOC::vrViewerTOC() {
    m_freezeStatus = false;
    m_viewerManager = nullptr;
}

vrViewerTOC::~vrViewerTOC() {}

void vrViewerTOC::FreezeBegin() {
    wxASSERT(!IsFreezed());
    m_freezeStatus = true;
    GetControl()->Freeze();
}

void vrViewerTOC::FreezeEnd() {
    wxASSERT(IsFreezed());
    m_freezeStatus = false;
    GetControl()->Thaw();
}

void vrViewerTOC::SetViewerLayerManager(vrViewerLayerManager* value) {
    wxASSERT(value);
    m_viewerManager = value;
}

/************************************ vrViewerTOCList **********************************************/
void vrViewerTOCList::OnMouseRightDown(wxMouseEvent& event) {
    if (m_checkList->GetCount() == 0) {
        return;
    }

    // hit test
    wxPoint myPos = event.GetPosition();
    int myItemID = m_checkList->HitTest(myPos);
    wxLogMessage("Item selected id is %d @ position %d - %d", myItemID, myPos.x, myPos.y);

    if (myItemID == wxNOT_FOUND) {
        return;
    }

    m_checkList->SetSelection(myItemID);
    wxASSERT(GetViewerLayerManager());
    vrRenderer* myRenderer = GetViewerLayerManager()->GetRenderer(myItemID);
    wxASSERT(myRenderer);

    wxMenu* myMenu = CreateContextualMenu(myRenderer, false);
    wxASSERT(myMenu);
    AppendPropertiesMenu(myMenu);
    GetControl()->PopupMenu(myMenu);

    wxDELETE(myMenu);
}

void vrViewerTOCList::OnMouseWheel(wxMouseEvent& event) {
    if (m_checkList->GetCount() == 0) {
        return;
    }

    int myItemSelected = GetSelection();
    if (myItemSelected == wxNOT_FOUND) {
        wxLogWarning("No item selected, select an item (%d)", myItemSelected);
        return;
    }

    // check if not the y axis
    if (event.GetWheelAxis() == 1) {
        return;
    }

    // Not used for now on...
    /*
     int myDelta = event.GetWheelDelta();
     int myRotation = event.GetWheelRotation();
     double myStep = myRotation / myDelta;
     wxLogMessage("Wheel rotation is %d with delta : %d, result is :%f",
     myRotation,
     myDelta,
     myStep);
     */

    int myRotation = event.GetWheelRotation();
    int myNewPosition = myItemSelected;
    // going up
    if (myRotation > 0) {
        if (myItemSelected == 0) {
            return;
        }
        myNewPosition--;
    }
    // going down
    else if (myRotation < 0) {
        if (myItemSelected == (signed)m_checkList->GetCount() - 1) {
            return;
        }
        myNewPosition++;
    } else {
        // myRotation == 0 MBP trackpad...
        return;
    }

    wxASSERT(GetViewerLayerManager());
    wxLogDebug("Moving item : %d to %d", myItemSelected, myNewPosition);
    GetViewerLayerManager()->Move(myItemSelected, myNewPosition);
}

void vrViewerTOCList::OnProperties(wxCommandEvent& event) {
    ShowProperties(GetSelection());
}

void vrViewerTOCList::OnSetColorPen(wxCommandEvent& event) {
    int mySelItem = GetSelection();
    if (SetColorPen(mySelItem)) {
        ReloadData();
    }
}

void vrViewerTOCList::OnSetColorBrush(wxCommandEvent& event) {
    int mySelItem = GetSelection();
    if (SetColorBrush(mySelItem)) {
        ReloadData();
    }
}

void vrViewerTOCList::OnSetTransparency(wxCommandEvent& event) {
    int mySelItem = GetSelection();
    wxASSERT(mySelItem != wxNOT_FOUND);
    wxASSERT(GetViewerLayerManager());

    vrRenderer* myRenderer = GetViewerLayerManager()->GetRenderer(mySelItem);
    if (myRenderer == nullptr) {
        return;
    }
    vrRender* myRender = myRenderer->GetRender();
    wxASSERT(myRender);

    wxNumberEntryDialog myNumDlg(GetControl(),
                                 "Adjust the transparency percent\n0 is fully opaque, 100 is fully transparent",
                                 "Transparency percent:", "Adjust Opacity", myRender->GetTransparency(), 0, 100);
    if (myNumDlg.ShowModal() == wxID_OK) {
        myRender->SetTransparency(myNumDlg.GetValue());
        SymbologyModified();
        ReloadData();
    }
}

void vrViewerTOCList::OnSetWidth(wxCommandEvent& event) {
    int mySelItem = GetSelection();
    if (SetWidth(mySelItem)) {
        ReloadData();
    }
}

void vrViewerTOCList::OnSetBrushStyle(wxCommandEvent& event) {
    int mySelItem = GetSelection();
    if (SetBrushStyle(mySelItem, event.GetId())) {
        ReloadData();
    }
}

void vrViewerTOCList::OnVisibleStatusChanged(wxCommandEvent& event) {
    wxASSERT(GetViewerLayerManager());
    vrRenderer* myItemRenderer = GetViewerLayerManager()->GetRenderer(event.GetInt());
    wxASSERT(myItemRenderer);
    myItemRenderer->SetVisible(m_checkList->IsChecked(event.GetInt()));
    SymbologyModified();
    ReloadData();
}

vrViewerTOCList::vrViewerTOCList(wxWindow* parent, wxWindowID id, const wxPoint& pos, const wxSize& size, int n,
                                 const wxString choices[], long style) {
    m_checkList = new wxCheckListBox(parent, id, pos, size, n, choices, style);

    // connect event
    m_checkList->Bind(wxEVT_COMMAND_CHECKLISTBOX_TOGGLED, &vrViewerTOCList::OnVisibleStatusChanged, this);
    m_checkList->Bind(wxEVT_RIGHT_DOWN, &vrViewerTOCList::OnMouseRightDown, this);
    m_checkList->Bind(wxEVT_MOUSEWHEEL, &vrViewerTOCList::OnMouseWheel, this);

    m_checkList->Bind(wxEVT_COMMAND_MENU_SELECTED, &vrViewerTOCList::OnSetColorPen, this, vrID_POPUP_PEN_COLOR);
    m_checkList->Bind(wxEVT_COMMAND_MENU_SELECTED, &vrViewerTOCList::OnProperties, this, vrID_POPUP_PROPERTIES);
    m_checkList->Bind(wxEVT_COMMAND_MENU_SELECTED, &vrViewerTOCList::OnSetColorBrush, this, vrID_POPUP_BRUSH_COLOR);
    m_checkList->Bind(wxEVT_COMMAND_MENU_SELECTED, &vrViewerTOCList::OnSetTransparency, this, vrID_POPUP_TRANSPARENCY);
    m_checkList->Bind(wxEVT_COMMAND_MENU_SELECTED, &vrViewerTOCList::OnSetWidth, this, vrID_POPUP_DRAWING_WIDTH);
    m_checkList->Bind(wxEVT_COMMAND_MENU_SELECTED, &vrViewerTOCList::OnSetBrushStyle, this, vrID_POPUP_BRUSH_SOLID,
                      vrID_POPUP_BRUSH_BDIAGONAL);
}

vrViewerTOCList::~vrViewerTOCList() {
    if (m_checkList == nullptr) {
        return;  // already destroyed with its parent
    }
    // disconnect event
    m_checkList->Unbind(wxEVT_RIGHT_DOWN, &vrViewerTOCList::OnMouseRightDown, this);
    m_checkList->Unbind(wxEVT_COMMAND_CHECKLISTBOX_TOGGLED, &vrViewerTOCList::OnVisibleStatusChanged, this);
    m_checkList->Unbind(wxEVT_MOUSEWHEEL, &vrViewerTOCList::OnMouseWheel, this);

    m_checkList->Unbind(wxEVT_COMMAND_MENU_SELECTED, &vrViewerTOCList::OnSetColorPen, this, vrID_POPUP_PEN_COLOR);
    m_checkList->Unbind(wxEVT_COMMAND_MENU_SELECTED, &vrViewerTOCList::OnProperties, this, vrID_POPUP_PROPERTIES);
    m_checkList->Unbind(wxEVT_COMMAND_MENU_SELECTED, &vrViewerTOCList::OnSetColorBrush, this, vrID_POPUP_BRUSH_COLOR);
    m_checkList->Unbind(wxEVT_COMMAND_MENU_SELECTED, &vrViewerTOCList::OnSetTransparency, this,
                        vrID_POPUP_TRANSPARENCY);
    m_checkList->Unbind(wxEVT_COMMAND_MENU_SELECTED, &vrViewerTOCList::OnSetWidth, this, vrID_POPUP_DRAWING_WIDTH);
    m_checkList->Unbind(wxEVT_COMMAND_MENU_SELECTED, &vrViewerTOCList::OnSetBrushStyle, this, vrID_POPUP_BRUSH_SOLID,
                        vrID_POPUP_BRUSH_BDIAGONAL);

    delete m_checkList.get();
}

bool vrViewerTOCList::Add(int index, vrRenderer* renderer) {
    if (index >= (signed)m_checkList->GetCount()) {
        int myPos = m_checkList->Append(renderer->GetLayer()->GetDisplayName().GetFullName());
        m_checkList->Check(myPos, renderer->GetVisible());
        return true;
    }

    // if index is -1, insert at the begining.
    if (index == -1) {
        index = 0;
    }

    int myPos = m_checkList->Insert(renderer->GetLayer()->GetDisplayName().GetFullName(), index);
    m_checkList->Check(myPos, renderer->GetVisible());
    return true;
}

bool vrViewerTOCList::Move(long oldpos, long newpos) {
    wxString myOldText = m_checkList->GetString(oldpos);
    bool myOldChecked = m_checkList->IsChecked(oldpos);
    bool myOldSelected = m_checkList->IsSelected(oldpos);

    // switching two values
    if (abs(oldpos - newpos) == 1) {
        m_checkList->SetString(oldpos, m_checkList->GetString(newpos));
        m_checkList->Check(oldpos, m_checkList->IsChecked(newpos));
        if (m_checkList->IsSelected(newpos)) {
            m_checkList->Select(oldpos);
        }

        m_checkList->SetString(newpos, myOldText);
        m_checkList->Check(newpos, myOldChecked);
        if (myOldSelected) {
            m_checkList->Select(newpos);
        }
    } else {
        int myNewPos = newpos;
        if (newpos > oldpos) {
            myNewPos = myNewPos - 1;
        }

        Remove(oldpos);
        m_checkList->Insert(myOldText, myNewPos);
        m_checkList->Check(myNewPos, myOldChecked);
        if (myOldSelected) {
            m_checkList->Select(myNewPos);
        }
    }
    return true;
}

bool vrViewerTOCList::Remove(int index) {
    wxASSERT(index != wxNOT_FOUND);
    m_checkList->Delete(index);
    return true;
}

int vrViewerTOCList::GetSelection() {
    return m_checkList->GetSelection();
}

wxControl* vrViewerTOCList::GetControl() {
    return m_checkList;
}

/************************************ vrViewerTOCTreeData ******************************************/
vrViewerTOCTreeData::vrViewerTOCTreeData() {
    m_itemType = vrTREEDATA_TYPE_INVALID;
    m_renderer = nullptr;
}

vrViewerTOCTreeData::~vrViewerTOCTreeData() {}

/************************************ vrViewerTOCTree **********************************************/
wxTreeItemId vrViewerTOCTree::_IndexToTree(wxTreeItemId root, const wxString& searchtext,
                                           vrVIEWERTOC_TREEDATA_TYPES searchtype) {
    wxTreeItemIdValue cookie;
    wxTreeItemId item = m_tree->GetFirstChild(root, cookie);

    while (item.IsOk()) {
        wxString sData = m_tree->GetItemText(item);
        vrViewerTOCTreeData* myData = (vrViewerTOCTreeData*)m_tree->GetItemData(item);
        if (searchtext.CompareTo(sData) == 0 && myData->m_itemType == searchtype) {
            return item;
        }
        if (m_tree->ItemHasChildren(item)) {
            wxTreeItemId search = _IndexToTree(item, searchtext, searchtype);
            if (search.IsOk()) {
                return search;
            }
        }
        item = m_tree->GetNextChild(root, cookie);
    }

    /* Not found */
    wxTreeItemId dummy;
    return dummy;
}

int vrViewerTOCTree::_TreeToIndex(wxTreeItemId treeitem, vrVIEWERTOC_TREEDATA_TYPES searchtype) {
    wxASSERT(m_tree);
    wxASSERT(GetViewerLayerManager());

    if (!treeitem.IsOk()) {
        return wxNOT_FOUND;
    }
    vrViewerTOCTreeData* myData = (vrViewerTOCTreeData*)m_tree->GetItemData(treeitem);
    if (myData == nullptr || myData->m_itemType != searchtype || myData->m_renderer == nullptr) {
        return wxNOT_FOUND;
    }

    for (int i = 0; i < GetViewerLayerManager()->GetCount(); i++) {
        if (GetViewerLayerManager()->GetRenderer(i) == myData->m_renderer) {
            return i;
        }
    }
    return wxNOT_FOUND;
}

wxTreeItemId vrViewerTOCTree::_RendererToTree(wxTreeItemId root, vrRenderer* renderer) {
    wxTreeItemIdValue cookie;
    wxTreeItemId item = m_tree->GetFirstChild(root, cookie);
    while (item.IsOk()) {
        vrViewerTOCTreeData* myData = (vrViewerTOCTreeData*)m_tree->GetItemData(item);
        if (myData != nullptr && myData->m_itemType == vrTREEDATA_TYPE_LAYER && myData->m_renderer == renderer) {
            return item;
        }
        if (m_tree->ItemHasChildren(item)) {
            wxTreeItemId search = _RendererToTree(item, renderer);
            if (search.IsOk()) {
                return search;
            }
        }
        item = m_tree->GetNextChild(root, cookie);
    }
    return wxTreeItemId();
}

// tree item of the layer at this index in the viewer layer manager
wxTreeItemId vrViewerTOCTree::_IndexToLayerItem(int index) {
    vrRenderer* myRenderer = GetViewerLayerManager()->GetRenderer(index);
    if (myRenderer == nullptr) {
        return wxTreeItemId();
    }
    return _RendererToTree(m_rootNode, myRenderer);
}

bool vrViewerTOCTree::_IsDescendant(wxTreeItemId item, wxTreeItemId ancestor) {
    wxTreeItemId myParent = m_tree->GetItemParent(item);
    while (myParent.IsOk()) {
        if (myParent == ancestor) {
            return true;
        }
        myParent = m_tree->GetItemParent(myParent);
    }
    return false;
}

void vrViewerTOCTree::_InitBitmapList() {
    // same order as vrVIEWERTOC_IMAGES_TYPES
    m_images.clear();
    for (vrBitmaps::ID_TOC myId : {vrBitmaps::FOLDER, vrBitmaps::POINT, vrBitmaps::LINE, vrBitmaps::POLYGON,
                                   vrBitmaps::RASTER, vrBitmaps::ELEVATION, vrBitmaps::COLTOP,
                                   vrBitmaps::WMS}) {
        m_images.push_back(vrBitmaps::GetTocBundle(myId));
    }
    m_tree->SetImages(m_images);

    // same order as vrVIEWERTOC_STATES_TYPES
    wxVector<wxBitmapBundle> myStates;
    myStates.push_back(vrBitmaps::GetTocBundle(vrBitmaps::CHECK_ON));
    myStates.push_back(vrBitmaps::GetTocBundle(vrBitmaps::CHECK_OFF));
    m_tree->SetStateImages(myStates);
}

int vrViewerTOCTree::AddLayerImage(const wxBitmapBundle& image) {
    m_images.push_back(image);
    m_tree->SetImages(m_images);
    return (int)m_images.size() - 1;
}

// icon for the type of the layer
int vrViewerTOCTree::GetLayerImage(vrRenderer* renderer) {
    vrLayer* myLayer = renderer->GetLayer();
    wxASSERT(myLayer);
    switch (myLayer->GetType()) {
        case vrDRIVER_VECTOR_C2P:
            // the geometry type is unknown when the layer is empty (new project)
            if (static_cast<vrLayerVectorC2P*>(myLayer)->GetActiveLayerType() == CT_DIP) {
                return vrVIEWERTOC_IMAGE_POINT;
            }
            return vrVIEWERTOC_IMAGE_POLYGON;

        case vrDRIVER_VECTOR_SHP:
        case vrDRIVER_VECTOR_MEMORY:
            switch (wkbFlatten(static_cast<vrLayerVector*>(myLayer)->GetGeometryType())) {
                case wkbPoint:
                case wkbMultiPoint:
                    return vrVIEWERTOC_IMAGE_POINT;
                case wkbLineString:
                case wkbMultiLineString:
                    return vrVIEWERTOC_IMAGE_LINE;
                default:
                    return vrVIEWERTOC_IMAGE_POLYGON;
            }

        case vrDRIVER_RASTER_C2D:
            return vrVIEWERTOC_IMAGE_COLTOP;

        case vrDRIVER_RASTER_WMS:
            return vrVIEWERTOC_IMAGE_WMS;

        default: {
            vrLayerRasterGDAL* myRaster = dynamic_cast<vrLayerRasterGDAL*>(myLayer);
            if (myRaster != nullptr && myRaster->IsContinuousData()) {
                return vrVIEWERTOC_IMAGE_ELEVATION;
            }
            return vrVIEWERTOC_IMAGE_RASTER;
        }
    }
}

void vrViewerTOCTree::_SetItemState(wxTreeItemId item, bool visible) {
    m_tree->SetItemState(item, visible ? vrVIEWERTOC_STATE_VISIBLE : vrVIEWERTOC_STATE_HIDDEN);
}

void vrViewerTOCTree::_FillTreeList(wxTreeItemId root, wxArrayTreeItemIds& array) {
    wxTreeItemIdValue cookie;
    wxTreeItemId myItem = m_tree->GetFirstChild(root, cookie);

    while (myItem.IsOk()) {
        array.Add(myItem);
        if (m_tree->ItemHasChildren(myItem)) {
            _FillTreeList(myItem, array);
        }
        myItem = m_tree->GetNextChild(root, cookie);
    }
}

void vrViewerTOCTree::_CopyTreeItems(wxTreeItemId origin, wxTreeItemId destination, bool isRoot) {
    wxTreeItemId myDestination = destination;
    if (isRoot) {
        // first loop, no recursivity
        vrViewerTOCTreeData* myDataOrigin = (vrViewerTOCTreeData*)m_tree->GetItemData(origin);
        vrViewerTOCTreeData* myDataCopy = new vrViewerTOCTreeData(*myDataOrigin);
        myDestination = m_tree->AppendItem(destination, m_tree->GetItemText(origin), m_tree->GetItemImage(origin), -1,
                                           myDataCopy);
        m_tree->SetItemState(myDestination, m_tree->GetItemState(origin));
    }

    wxTreeItemIdValue cookie;
    wxTreeItemId myItem = m_tree->GetFirstChild(origin, cookie);
    ;

    while (myItem.IsOk()) {
        vrViewerTOCTreeData* myDataOrigin = (vrViewerTOCTreeData*)m_tree->GetItemData(myItem);
        vrViewerTOCTreeData* myDataCopy = new vrViewerTOCTreeData(*myDataOrigin);
        wxTreeItemId myCopyItem = m_tree->AppendItem(myDestination, m_tree->GetItemText(myItem),
                                                     m_tree->GetItemImage(myItem), -1, myDataCopy);
        m_tree->SetItemState(myCopyItem, m_tree->GetItemState(myItem));

        if (m_tree->ItemHasChildren(myItem)) {
            _CopyTreeItems(myItem, myCopyItem, false);
        }
        myItem = m_tree->GetNextChild(origin, cookie);
    }
}

void vrViewerTOCTree::_MoveLayer(wxTreeItemId origin, wxTreeItemId destination) {
    vrViewerTOCTreeData* myDataOrigin = (vrViewerTOCTreeData*)m_tree->GetItemData(origin);
    vrViewerTOCTreeData* myDataCopy = new vrViewerTOCTreeData(*myDataOrigin);

    wxTreeItemId myDestParent = m_tree->GetItemParent(destination);
    wxTreeItemId myTarget = m_tree->GetPrevSibling(destination);
    if (!myTarget.IsOk()) {
        myTarget = 0;
    }
    wxASSERT(myDestParent.IsOk());
    // insert item before destination
    wxTreeItemId myNewId = m_tree->InsertItem(myDestParent, myTarget, m_tree->GetItemText(origin),
                                              m_tree->GetItemImage(origin), -1, myDataCopy);
    m_tree->SetItemState(myNewId, m_tree->GetItemState(origin));
    // a group is moved with its content
    _CopyTreeItems(origin, myNewId, false);
    m_tree->SelectItem(myNewId);

    // the origin must be removed before reordering: otherwise its layers are found twice
    m_tree->Delete(origin);
    _ReorderFromTree();
}

void vrViewerTOCTree::_MoveToEnd(wxTreeItemId origin) {
    _CopyTreeItems(origin, m_rootNode);
    m_tree->Delete(origin);
    _ReorderFromTree();
}

// insert an item after previous, or as the first child if previous isn't valid
wxTreeItemId vrViewerTOCTree::_InsertAfter(wxTreeItemId parent, wxTreeItemId previous, const wxString& text, int image,
                                           bool visible, vrViewerTOCTreeData* data) {
    wxTreeItemId myItem;
    if (previous.IsOk()) {
        myItem = m_tree->InsertItem(parent, previous, text, image, -1, data);
    } else {
        myItem = m_tree->PrependItem(parent, text, image, -1, data);
    }
    _SetItemState(myItem, visible);
    return myItem;
}

vrViewerTOCNode vrViewerTOCTree::_GetNode(wxTreeItemId item) {
    vrViewerTOCTreeData* myData = (vrViewerTOCTreeData*)m_tree->GetItemData(item);
    wxASSERT(myData);

    vrViewerTOCNode myNode;
    myNode.m_itemType = myData->m_itemType;
    myNode.m_renderer = myData->m_renderer;
    myNode.m_name = m_tree->GetItemText(item);
    myNode.m_visible = _IsVisible(item);
    myNode.m_expanded = m_tree->ItemHasChildren(item) && m_tree->IsExpanded(item);

    wxTreeItemIdValue cookie;
    wxTreeItemId myChild = m_tree->GetFirstChild(item, cookie);
    while (myChild.IsOk()) {
        myNode.m_children.push_back(_GetNode(myChild));
        myChild = m_tree->GetNextChild(item, cookie);
    }
    return myNode;
}

wxTreeItemId vrViewerTOCTree::_InsertNode(wxTreeItemId parent, wxTreeItemId previous, const vrViewerTOCNode& node) {
    vrViewerTOCTreeData* myData = new vrViewerTOCTreeData();
    myData->m_itemType = node.m_itemType;

    if (node.m_itemType == vrTREEDATA_TYPE_LAYER) {
        wxASSERT(node.m_renderer);
        myData->m_renderer = node.m_renderer;
        wxTreeItemId myItem = _InsertAfter(parent, previous,
                                           node.m_renderer->GetLayer()->GetDisplayName().GetFullName(),
                                           GetLayerImage(node.m_renderer), node.m_renderer->GetVisible(), myData);
        if (node.m_renderer->IsInEdition()) {
            m_tree->SetItemFont(myItem, m_tree->GetFont().Underlined());
        }
        return myItem;
    }

    wxTreeItemId myGroup = _InsertAfter(parent, previous, node.m_name, vrVIEWERTOC_IMAGE_GROUP, node.m_visible, myData);
    wxTreeItemId myPrevious;
    for (const vrViewerTOCNode& myChild : node.m_children) {
        myPrevious = _InsertNode(myGroup, myPrevious, myChild);
    }
    if (node.m_expanded && !node.m_children.empty()) {
        m_tree->Expand(myGroup);
    }
    return myGroup;
}

// copy of a node with only the groups and the layers in remaining. Those layers are removed from remaining, so that a
// layer is never used twice. The returned type is invalid if the node itself must be ignored.
vrViewerTOCNode vrViewerTOCTree::_FilterNode(const vrViewerTOCNode& node, std::vector<vrRenderer*>& remaining) {
    vrViewerTOCNode myNode;
    if (node.m_itemType == vrTREEDATA_TYPE_LAYER) {
        std::vector<vrRenderer*>::iterator myFound = std::find(remaining.begin(), remaining.end(), node.m_renderer);
        if (myFound == remaining.end()) {
            return myNode;
        }
        remaining.erase(myFound);
        myNode.m_itemType = vrTREEDATA_TYPE_LAYER;
        myNode.m_renderer = node.m_renderer;
        return myNode;
    }

    if (node.m_itemType == vrTREEDATA_TYPE_GROUP) {
        myNode.m_itemType = vrTREEDATA_TYPE_GROUP;
        myNode.m_name = node.m_name;
        myNode.m_visible = node.m_visible;
        myNode.m_expanded = node.m_expanded;
        for (const vrViewerTOCNode& myChild : node.m_children) {
            vrViewerTOCNode myFiltered = _FilterNode(myChild, remaining);
            if (myFiltered.m_itemType != vrTREEDATA_TYPE_INVALID) {
                myNode.m_children.push_back(myFiltered);
            }
        }
    }
    return myNode;
}

// remove a group, its content takes its place (the order of the layers doesn't change)
void vrViewerTOCTree::_RemoveGroup(wxTreeItemId group) {
    vrViewerTOCNode myNode = _GetNode(group);
    wxTreeItemId myParent = m_tree->GetItemParent(group);
    wxTreeItemId myPrevious = group;
    for (const vrViewerTOCNode& myChild : myNode.m_children) {
        myPrevious = _InsertNode(myParent, myPrevious, myChild);
    }
    m_tree->Delete(group);
}

void vrViewerTOCTree::_SetVisible(wxTreeItemId item, bool visible) {
    vrViewerTOCTreeData* myData = (vrViewerTOCTreeData*)m_tree->GetItemData(item);
    wxASSERT(myData);

    _SetItemState(item, visible);

    if (myData->m_itemType == vrTREEDATA_TYPE_LAYER) {
        int myItemIndex = _TreeToIndex(item, vrTREEDATA_TYPE_LAYER);
        wxASSERT(myItemIndex != wxNOT_FOUND);
        vrRenderer* myRenderer = GetViewerLayerManager()->GetRenderer(myItemIndex);
        if (myRenderer != nullptr) {
            myRenderer->SetVisible(visible);
        }
    } else {
        // the layers of the group keep their own visibility
        _UpdateHiddenByGroup(m_rootNode, false);
    }
}

// tell the layers if they are in a hidden group (at any level), returns true if the map changes
bool vrViewerTOCTree::_UpdateHiddenByGroup(wxTreeItemId root, bool hidden) {
    bool myChanged = false;
    wxTreeItemIdValue cookie;
    wxTreeItemId myItem = m_tree->GetFirstChild(root, cookie);
    while (myItem.IsOk()) {
        vrViewerTOCTreeData* myData = (vrViewerTOCTreeData*)m_tree->GetItemData(myItem);
        if (myData->m_itemType == vrTREEDATA_TYPE_GROUP) {
            myChanged |= _UpdateHiddenByGroup(myItem, hidden || !_IsVisible(myItem));
        } else if (myData->m_renderer != nullptr) {
            bool myWasDisplayed = myData->m_renderer->IsDisplayed();
            myData->m_renderer->SetHiddenByGroup(hidden);
            myChanged |= myWasDisplayed != myData->m_renderer->IsDisplayed();
        }
        myItem = m_tree->GetNextChild(root, cookie);
    }
    return myChanged;
}

bool vrViewerTOCTree::_IsVisible(wxTreeItemId item) {
    return m_tree->GetItemState(item) == vrVIEWERTOC_STATE_VISIBLE;
}

void vrViewerTOCTree::_ReorderFromTree() {
    // put the renderers in the order of the layers in the tree (groups included). The layers before the actual one
    // are already in place, so the actual layer is always moved up.
    bool myNeedReload = _UpdateHiddenByGroup(m_rootNode, false);
    wxArrayTreeItemIds myIdList;
    _FillTreeList(m_rootNode, myIdList);
    int myLayerIndex = 0;
    for (unsigned int i = 0; i < myIdList.GetCount(); i++) {
        vrViewerTOCTreeData* myData = (vrViewerTOCTreeData*)m_tree->GetItemData(myIdList.Item(i));
        wxASSERT(myData);
        if (myData->m_itemType != vrTREEDATA_TYPE_LAYER) {
            continue;
        }
        int iViewerLMIndex = _TreeToIndex(myIdList.Item(i), vrTREEDATA_TYPE_LAYER);
        if (iViewerLMIndex == wxNOT_FOUND) {
            wxLogError(_("Error layer '%s' not found into ViewerLayerManager!"), m_tree->GetItemText(myIdList.Item(i)));
            continue;
        }

        if (iViewerLMIndex != myLayerIndex) {
            GetViewerLayerManager()->Move(iViewerLMIndex, myLayerIndex);
            myNeedReload = false;  // done by Move()
        }
        myLayerIndex++;
    }

    // a layer was moved into or out of a hidden group but the order is the same
    if (myNeedReload) {
        ReloadData();
    }
}

void vrViewerTOCTree::OnMouseDown(wxMouseEvent& event) {
    int flags = 0;
    wxTreeItemId clickedid = m_tree->HitTest(event.GetPosition(), flags);
    if (flags & wxTREE_HITTEST_ONITEMSTATEICON) {
        vrViewerTOCTreeData* myData = (vrViewerTOCTreeData*)m_tree->GetItemData(clickedid);
        switch (myData->m_itemType) {
            case vrTREEDATA_TYPE_LAYER: {
                int myItemIndex = _TreeToIndex(clickedid, myData->m_itemType);
                if (myItemIndex == wxNOT_FOUND) {
                    return;
                }

                bool visible = _IsVisible(clickedid);
                _SetVisible(clickedid, !visible);
                SymbologyModified();
                ReloadData();
            } break;

            case vrTREEDATA_TYPE_GROUP: {
                _SetVisible(clickedid, !_IsVisible(clickedid));
                SymbologyModified();
                ReloadData();
            } break;

            default:
                wxLogError(_("Case not supported!"));
                break;
        }
        return;
    }
    event.Skip();
}

void vrViewerTOCTree::OnItemRightDown(wxTreeEvent& event) {
    m_tree->SelectItem(event.GetItem());
    vrViewerTOCTreeData* myItemData = (vrViewerTOCTreeData*)m_tree->GetItemData(event.GetItem());
    wxASSERT(myItemData);
    wxMenu* myMenu = nullptr;
    if (myItemData->m_itemType == vrTREEDATA_TYPE_LAYER) {
        int myItemIndex = _TreeToIndex(event.GetItem(), vrTREEDATA_TYPE_LAYER);
        vrRenderer* myRenderer = GetViewerLayerManager()->GetRenderer(myItemIndex);
        wxASSERT(myRenderer);
        myMenu = CreateContextualMenu(myRenderer, m_useGroupMenu);
        wxASSERT(myMenu);
        AppendPropertiesMenu(myMenu);
    } else {
        myMenu = CreateGroupContextualMenu(true);
    }
    wxASSERT(myMenu);
    GetControl()->PopupMenu(myMenu);
    wxDELETE(myMenu);
    event.Skip();
}

// right click on the empty area: the items are handled by OnItemRightDown
void vrViewerTOCTree::OnMouseRightDown(wxMouseEvent& event) {
    int flags = 0;
    if (!m_useGroupMenu || m_tree->HitTest(event.GetPosition(), flags).IsOk()) {
        event.Skip();
        return;
    }
    wxMenu* myMenu = CreateGroupContextualMenu(false);
    wxASSERT(myMenu);
    GetControl()->PopupMenu(myMenu);
    wxDELETE(myMenu);
}

wxMenu* vrViewerTOCTree::CreateGroupContextualMenu(bool ongroup) {
    wxMenu* myMenu = new wxMenu();
    if (m_useGroupMenu) {
        myMenu->Append(vrID_POPUP_GROUP_ADD, _("Add Group"));
    }
    if (!ongroup) {
        return myMenu;
    }
    if (m_useGroupMenu) {
        myMenu->Append(vrID_POPUP_GROUP_RENAME, _("Rename Group"));
        myMenu->Append(vrID_POPUP_GROUP_REMOVE, _("Remove Group (keep layers)"));
        myMenu->AppendSeparator();
    }
    myMenu->Append(vrID_POPUP_TRANSPARENCY, _("Set Transparency..."));
    return myMenu;
}

void vrViewerTOCTree::OnProperties(wxCommandEvent& event) {
    ShowProperties(_TreeToIndex(m_tree->GetSelection(), vrTREEDATA_TYPE_LAYER));
}

void vrViewerTOCTree::OnSetColorPen(wxCommandEvent& event) {
    int mySelItem = _TreeToIndex(m_tree->GetSelection(), vrTREEDATA_TYPE_LAYER);
    if (SetColorPen(mySelItem)) {
        ReloadData();
    }
}

void vrViewerTOCTree::OnSetColorBrush(wxCommandEvent& event) {
    int mySelItem = _TreeToIndex(m_tree->GetSelection(), vrTREEDATA_TYPE_LAYER);
    if (SetColorBrush(mySelItem)) {
        ReloadData();
    }
}

void vrViewerTOCTree::OnSetBrushStyle(wxCommandEvent& event) {
    int mySelItem = _TreeToIndex(m_tree->GetSelection(), vrTREEDATA_TYPE_LAYER);
    if (SetBrushStyle(mySelItem, event.GetId())) {
        ReloadData();
    }
}

void vrViewerTOCTree::OnSetWidth(wxCommandEvent& event) {
    int mySelItem = _TreeToIndex(m_tree->GetSelection(), vrTREEDATA_TYPE_LAYER);
    if (SetWidth(mySelItem)) {
        ReloadData();
    }
}

void vrViewerTOCTree::OnSetTransparency(wxCommandEvent& event) {
    // apply transparency recursively
    wxTreeItemId mySelectedId = m_tree->GetSelection();
    wxArrayTreeItemIds myListIds;
    myListIds.Add(mySelectedId);
    vrViewerTOCTreeData* myItemData = (vrViewerTOCTreeData*)m_tree->GetItemData(mySelectedId);
    wxASSERT(myItemData);
    int myActualTransparancy = 0;
    if (myItemData->m_itemType == vrTREEDATA_TYPE_GROUP) {
        _FillTreeList(mySelectedId, myListIds);
    } else {
        int myLayerUniqueIndex = _TreeToIndex(myListIds.Item(0), vrTREEDATA_TYPE_LAYER);
        wxASSERT(myLayerUniqueIndex != wxNOT_FOUND);
        vrRenderer* myRenderer = GetViewerLayerManager()->GetRenderer(myLayerUniqueIndex);
        if (myRenderer == nullptr) {
            return;
        }
        vrRender* myRender = myRenderer->GetRender();
        wxASSERT(myRender);
        myActualTransparancy = myRender->GetTransparency();
    }

    // ask transparency
    wxNumberEntryDialog myNumDlg(GetControl(),
                                 "Adjust the transparency percent\n0 is fully opaque, 100 is fully transparent",
                                 "Transparency percent:", "Adjust Opacity", myActualTransparancy, 0, 100);
    if (myNumDlg.ShowModal() != wxID_OK) {
        return;
    }

    for (unsigned int i = 0; i < myListIds.GetCount(); i++) {
        int myLayerIndex = _TreeToIndex(myListIds.Item(i), vrTREEDATA_TYPE_LAYER);
        if (myLayerIndex == wxNOT_FOUND) {
            continue;
        }
        vrRender* myRender = GetViewerLayerManager()->GetRenderer(myLayerIndex)->GetRender();
        wxASSERT(myRender);
        myRender->SetTransparency(myNumDlg.GetValue());
    }
    SymbologyModified();
    ReloadData();
}

void vrViewerTOCTree::OnNewGroup(wxCommandEvent& event) {
    wxString myGroupNameOrigin = _("New group");
    wxString myGroupName = myGroupNameOrigin;
    int index = 1;
    while (_IndexToTree(m_rootNode, myGroupName, vrTREEDATA_TYPE_GROUP).IsOk()) {
        myGroupName = myGroupNameOrigin + wxString::Format(_T(" %d"), index);
        index++;
    }
    AddGroup(myGroupName);
    SymbologyModified();
}

void vrViewerTOCTree::OnRenameGroup(wxCommandEvent& event) {
    wxTreeItemId myItem = m_tree->GetSelection();
    if (myItem.IsOk()) {
        m_tree->EditLabel(myItem);  // see OnEditStart and OnEditStop
    }
}

void vrViewerTOCTree::OnRemoveGroup(wxCommandEvent& event) {
    wxTreeItemId myItem = m_tree->GetSelection();
    if (!myItem.IsOk()) {
        return;
    }
    vrViewerTOCTreeData* myData = (vrViewerTOCTreeData*)m_tree->GetItemData(myItem);
    if (myData == nullptr || myData->m_itemType != vrTREEDATA_TYPE_GROUP) {
        return;
    }
    _RemoveGroup(myItem);
    SymbologyModified();
    if (_UpdateHiddenByGroup(m_rootNode, false)) {
        ReloadData();  // the group was hidden
    }
}

void vrViewerTOCTree::OnDragStart(wxTreeEvent& event) {
    m_dragItemID = wxTreeItemId();
    wxASSERT(!m_dragItemID.IsOk());

    m_dragItemID = event.GetItem();
    if (m_dragItemID == m_rootNode) {
        wxLogWarning("This can't be dragged!");
        return;
    }

    vrViewerTOCTreeData* myData = (vrViewerTOCTreeData*)m_tree->GetItemData(m_dragItemID);
    wxASSERT(myData);

    switch (myData->m_itemType) {
        case vrTREEDATA_TYPE_LAYER:
        case vrTREEDATA_TYPE_GROUP:
            event.Allow();
            break;

        default:
            wxLogWarning("This can't be dragged!");
            break;
    }
}

void vrViewerTOCTree::OnDragStop(wxTreeEvent& event) {
    if (!m_dragItemID.IsOk()) {
        return;
    }

    wxTreeItemId myItemStart = m_dragItemID;
    wxTreeItemId myItemStop = event.GetItem();
    m_dragItemID = wxTreeItemId();

    if (myItemStart == myItemStop) {
        return;
    }

    if (myItemStop == nullptr || !myItemStop.IsOk()) {
        // dropped on the empty area: moved out of its group, at the end. Dropping outside of the tree does nothing.
        if (m_tree->GetScreenRect().Contains(wxGetMousePosition())) {
            _MoveToEnd(myItemStart);
            SymbologyModified();
        }
        return;
    }

    // a group can't be dropped into its own content
    if (_IsDescendant(myItemStop, myItemStart)) {
        return;
    }

    vrViewerTOCTreeData* myDataStop = (vrViewerTOCTreeData*)m_tree->GetItemData(myItemStop);
    if (myDataStop == nullptr) {
        return;
    }

    bool m_allreadyFreezed = IsFreezed();
    if (!m_allreadyFreezed) {
        FreezeBegin();
    }

    // drag into group
    if (myDataStop->m_itemType == vrTREEDATA_TYPE_GROUP) {
        _CopyTreeItems(myItemStart, myItemStop);
        m_tree->Delete(myItemStart);
        _ReorderFromTree();
    }

    if (myDataStop->m_itemType == vrTREEDATA_TYPE_LAYER) {
        if (myItemStop == m_tree->GetNextSibling(myItemStart)) {
            if (!m_allreadyFreezed) {
                FreezeEnd();
            }
            return;
        }
        // moves, deletes the origin and reorders
        _MoveLayer(myItemStart, myItemStop);
    }

    SymbologyModified();
    if (!m_allreadyFreezed) {
        FreezeEnd();
    }
}

void vrViewerTOCTree::OnEditStart(wxTreeEvent& event) {
    vrViewerTOCTreeData* myData = (vrViewerTOCTreeData*)m_tree->GetItemData(event.GetItem());
    wxASSERT(myData);

    if (myData->m_itemType != vrTREEDATA_TYPE_GROUP) {
        event.Veto();
        return;
    }
    wxLogMessage("Starting edition");
    event.Allow();
    event.Skip();
}

void vrViewerTOCTree::OnEditStop(wxTreeEvent& event) {
    if (event.IsEditCancelled()) {
        return;
    }
    if (event.GetLabel().Strip(wxString::both).IsEmpty()) {
        event.Veto();
        return;
    }
    SymbologyModified();
}

vrViewerTOCTree::vrViewerTOCTree(wxWindow* parent, wxWindowID id, const wxPoint& pos, const wxSize& size, long style) {
    m_tree = new wxTreeCtrl(parent, id, pos, size, style);
    m_rootNode = m_tree->AddRoot("Project");
    SetUseGroupMenu(false);
    _InitBitmapList();

    // connect event
    m_tree->Bind(wxEVT_LEFT_DOWN, &vrViewerTOCTree::OnMouseDown, this);
    m_tree->Bind(wxEVT_COMMAND_TREE_ITEM_RIGHT_CLICK, &vrViewerTOCTree::OnItemRightDown, this);
    m_tree->Bind(wxEVT_RIGHT_DOWN, &vrViewerTOCTree::OnMouseRightDown, this);
    m_tree->Bind(wxEVT_COMMAND_TREE_BEGIN_DRAG, &vrViewerTOCTree::OnDragStart, this);
    m_tree->Bind(wxEVT_COMMAND_TREE_END_DRAG, &vrViewerTOCTree::OnDragStop, this);
    m_tree->Bind(wxEVT_COMMAND_TREE_BEGIN_LABEL_EDIT, &vrViewerTOCTree::OnEditStart, this);
    m_tree->Bind(wxEVT_COMMAND_TREE_END_LABEL_EDIT, &vrViewerTOCTree::OnEditStop, this);

    m_tree->Bind(wxEVT_COMMAND_MENU_SELECTED, &vrViewerTOCTree::OnNewGroup, this, vrID_POPUP_GROUP_ADD);
    m_tree->Bind(wxEVT_COMMAND_MENU_SELECTED, &vrViewerTOCTree::OnRenameGroup, this, vrID_POPUP_GROUP_RENAME);
    m_tree->Bind(wxEVT_COMMAND_MENU_SELECTED, &vrViewerTOCTree::OnRemoveGroup, this, vrID_POPUP_GROUP_REMOVE);
    m_tree->Bind(wxEVT_COMMAND_MENU_SELECTED, &vrViewerTOCTree::OnSetTransparency, this, vrID_POPUP_TRANSPARENCY);
    m_tree->Bind(wxEVT_COMMAND_MENU_SELECTED, &vrViewerTOCTree::OnSetColorPen, this, vrID_POPUP_PEN_COLOR);
    m_tree->Bind(wxEVT_COMMAND_MENU_SELECTED, &vrViewerTOCTree::OnProperties, this, vrID_POPUP_PROPERTIES);
    m_tree->Bind(wxEVT_COMMAND_MENU_SELECTED, &vrViewerTOCTree::OnSetWidth, this, vrID_POPUP_DRAWING_WIDTH);
    m_tree->Bind(wxEVT_COMMAND_MENU_SELECTED, &vrViewerTOCTree::OnSetColorBrush, this, vrID_POPUP_BRUSH_COLOR);
    m_tree->Bind(wxEVT_COMMAND_MENU_SELECTED, &vrViewerTOCTree::OnSetBrushStyle, this, vrID_POPUP_BRUSH_SOLID,
                 vrID_POPUP_BRUSH_BDIAGONAL);
}

vrViewerTOCTree::~vrViewerTOCTree() {
    if (m_tree == nullptr) {
        return;  // already destroyed with its parent
    }
    // disconnect event
    m_tree->Unbind(wxEVT_LEFT_DOWN, &vrViewerTOCTree::OnMouseDown, this);
    m_tree->Unbind(wxEVT_COMMAND_TREE_ITEM_RIGHT_CLICK, &vrViewerTOCTree::OnItemRightDown, this);
    m_tree->Unbind(wxEVT_RIGHT_DOWN, &vrViewerTOCTree::OnMouseRightDown, this);
    m_tree->Unbind(wxEVT_COMMAND_TREE_BEGIN_DRAG, &vrViewerTOCTree::OnDragStart, this);
    m_tree->Unbind(wxEVT_COMMAND_TREE_END_DRAG, &vrViewerTOCTree::OnDragStop, this);
    m_tree->Unbind(wxEVT_COMMAND_TREE_BEGIN_LABEL_EDIT, &vrViewerTOCTree::OnEditStart, this);
    m_tree->Unbind(wxEVT_COMMAND_TREE_END_LABEL_EDIT, &vrViewerTOCTree::OnEditStop, this);

    m_tree->Unbind(wxEVT_COMMAND_MENU_SELECTED, &vrViewerTOCTree::OnNewGroup, this, vrID_POPUP_GROUP_ADD);
    m_tree->Unbind(wxEVT_COMMAND_MENU_SELECTED, &vrViewerTOCTree::OnRenameGroup, this, vrID_POPUP_GROUP_RENAME);
    m_tree->Unbind(wxEVT_COMMAND_MENU_SELECTED, &vrViewerTOCTree::OnRemoveGroup, this, vrID_POPUP_GROUP_REMOVE);
    m_tree->Unbind(wxEVT_COMMAND_MENU_SELECTED, &vrViewerTOCTree::OnSetTransparency, this, vrID_POPUP_TRANSPARENCY);
    m_tree->Unbind(wxEVT_COMMAND_MENU_SELECTED, &vrViewerTOCTree::OnSetColorPen, this, vrID_POPUP_PEN_COLOR);
    m_tree->Unbind(wxEVT_COMMAND_MENU_SELECTED, &vrViewerTOCTree::OnProperties, this, vrID_POPUP_PROPERTIES);
    m_tree->Unbind(wxEVT_COMMAND_MENU_SELECTED, &vrViewerTOCTree::OnSetWidth, this, vrID_POPUP_DRAWING_WIDTH);
    m_tree->Unbind(wxEVT_COMMAND_MENU_SELECTED, &vrViewerTOCTree::OnSetColorBrush, this, vrID_POPUP_BRUSH_COLOR);
    m_tree->Unbind(wxEVT_COMMAND_MENU_SELECTED, &vrViewerTOCTree::OnSetBrushStyle, this, vrID_POPUP_BRUSH_SOLID,
                   vrID_POPUP_BRUSH_BDIAGONAL);

    delete m_tree.get();
}

bool vrViewerTOCTree::Add(int index, vrRenderer* renderer) {
    vrViewerTOCTreeData* myData = new vrViewerTOCTreeData();
    myData->m_itemType = vrTREEDATA_TYPE_LAYER;
    myData->m_renderer = renderer;
    int myImage = GetLayerImage(renderer);
    bool myVisible = renderer->GetVisible();
    wxString myName = renderer->GetLayer()->GetDisplayName().GetFullName();

    // if index is -1, insert at the begining.
    if (index <= 0) {
        _InsertAfter(m_rootNode, wxTreeItemId(), myName, myImage, myVisible, myData);
        return true;
    }

    // index is a position in the viewer layer manager, not in the tree (which also contains groups). The renderer is
    // already in the manager: insert the item before the one of the next layer.
    wxTreeItemId myNext;
    if (index + 1 < GetViewerLayerManager()->GetCount()) {
        myNext = _IndexToLayerItem(index + 1);
    }
    if (!myNext.IsOk()) {
        _SetItemState(m_tree->AppendItem(m_rootNode, myName, myImage, -1, myData), myVisible);
        return true;
    }

    // before the first layer of a group: insert before the group, not into it
    wxTreeItemId myParent = m_tree->GetItemParent(myNext);
    while (myParent != m_rootNode && !m_tree->GetPrevSibling(myNext).IsOk()) {
        myNext = myParent;
        myParent = m_tree->GetItemParent(myNext);
    }
    _InsertAfter(myParent, m_tree->GetPrevSibling(myNext), myName, myImage, myVisible, myData);
    _UpdateHiddenByGroup(m_rootNode, false);  // maybe added into a hidden group
    return true;
}

bool vrViewerTOCTree::Move(long oldpos, long newpos) {
    // do nothing, move is made with drag'n'drop
    return true;
}

bool vrViewerTOCTree::Remove(int index) {
    // search for the item of this renderer
    wxTreeItemId myFound = _IndexToLayerItem(index);
    if (!myFound.IsOk()) {
        wxLogError(_("Error, item %d not found!!!"), index);
        return false;
    }

    m_tree->Delete(myFound);
    return true;
}

int vrViewerTOCTree::GetSelection() {
    if (!m_tree->GetSelection().IsOk()) {
        return wxNOT_FOUND;
    }

    wxTreeItemId mySelTreeId = m_tree->GetSelection();
    return _TreeToIndex(mySelTreeId, vrTREEDATA_TYPE_LAYER);
}

wxControl* vrViewerTOCTree::GetControl() {
    return m_tree;  // nullptr once the parent window destroyed the control
}

bool vrViewerTOCTree::AddGroup(const wxString& name) {
    vrViewerTOCTreeData* myData = new vrViewerTOCTreeData();
    myData->m_itemType = vrTREEDATA_TYPE_GROUP;

    _SetItemState(m_tree->AppendItem(m_rootNode, name, vrVIEWERTOC_IMAGE_GROUP, -1, myData), true);
    return true;
}

void vrViewerTOCTree::ClearGroups() {
    wxTreeItemIdValue cookie;
    wxTreeItemId myItem = m_tree->GetFirstChild(m_rootNode, cookie);
    while (myItem.IsOk()) {
        wxTreeItemId myNext = m_tree->GetNextSibling(myItem);
        vrViewerTOCTreeData* myData = (vrViewerTOCTreeData*)m_tree->GetItemData(myItem);
        if (myData->m_itemType == vrTREEDATA_TYPE_GROUP) {
            // the content takes the place of the group: continue with it, it may contain groups
            wxTreeItemId myPrevious = m_tree->GetPrevSibling(myItem);
            _RemoveGroup(myItem);
            myNext = myPrevious.IsOk() ? m_tree->GetNextSibling(myPrevious) : m_tree->GetFirstChild(m_rootNode, cookie);
        }
        myItem = myNext;
    }
    if (_UpdateHiddenByGroup(m_rootNode, false) && !IsFreezed()) {
        ReloadData();
    }
}

std::vector<vrViewerTOCNode> vrViewerTOCTree::GetStructure() {
    std::vector<vrViewerTOCNode> myStructure;
    wxTreeItemIdValue cookie;
    wxTreeItemId myItem = m_tree->GetFirstChild(m_rootNode, cookie);
    while (myItem.IsOk()) {
        myStructure.push_back(_GetNode(myItem));
        myItem = m_tree->GetNextChild(m_rootNode, cookie);
    }
    return myStructure;
}

void vrViewerTOCTree::SetStructure(const std::vector<vrViewerTOCNode>& structure) {
    wxASSERT(GetViewerLayerManager());
    std::vector<vrRenderer*> myRemaining;
    for (int i = 0; i < GetViewerLayerManager()->GetCount(); i++) {
        myRemaining.push_back(GetViewerLayerManager()->GetRenderer(i));
    }

    // avoid a reload for each layer moved
    bool myAlreadyFreezed = IsFreezed();
    if (!myAlreadyFreezed) {
        GetViewerLayerManager()->FreezeBegin();
    }

    m_dragItemID = wxTreeItemId();
    m_tree->DeleteChildren(m_rootNode);
    wxTreeItemId myPrevious;
    for (const vrViewerTOCNode& myNode : structure) {
        vrViewerTOCNode myFiltered = _FilterNode(myNode, myRemaining);
        if (myFiltered.m_itemType != vrTREEDATA_TYPE_INVALID) {
            myPrevious = _InsertNode(m_rootNode, myPrevious, myFiltered);
        }
    }
    // every layer must stay in the tree
    for (vrRenderer* myRenderer : myRemaining) {
        vrViewerTOCNode myNode;
        myNode.m_itemType = vrTREEDATA_TYPE_LAYER;
        myNode.m_renderer = myRenderer;
        myPrevious = _InsertNode(m_rootNode, myPrevious, myNode);
    }
    _UpdateHiddenByGroup(m_rootNode, false);  // before reordering: no reload while frozen
    _ReorderFromTree();

    if (!myAlreadyFreezed) {
        GetViewerLayerManager()->FreezeEnd();
    }
}

bool vrViewerTOCTree::SetEditStyle(int index) {
    // search for the item of this renderer
    wxTreeItemId myFound = _IndexToLayerItem(index);
    if (!myFound.IsOk()) {
        wxLogError(_("Error, item %d not found!!!"), index);
        return false;
    }

    wxFont myUnderlineFont = m_tree->GetFont();
    m_tree->SetItemFont(myFound, myUnderlineFont.Underlined());
    return true;
}

bool vrViewerTOCTree::SetNormalStyle(int index) {
    // search for the item of this renderer
    wxTreeItemId myFound = _IndexToLayerItem(index);
    if (!myFound.IsOk()) {
        wxLogError(_("Error, item %d not found!!!"), index);
        return false;
    }

    wxFont myUnderlineFont = m_tree->GetFont();
    m_tree->SetItemFont(myFound, myUnderlineFont);
    return true;
}
