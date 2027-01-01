/***************************************************************************
 vrviewertoc.h
 Default TOC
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
#ifndef _VRVIEWERTOC_H
#define _VRVIEWERTOC_H

#include "wx/wxprec.h"

#ifndef WX_PRECOMP

#include <wx/wx.h>

#endif

#include <wx/treectrl.h>

#include <vector>

class vrRenderer;

class vrViewerLayerManager;

// event ID
const int vrID_VIEWERTOC_BASE = 100;
const int vrID_POPUP_REMOVE = wxID_HIGHEST + 1 + vrID_VIEWERTOC_BASE;
const int vrID_POPUP_TRANSPARENCY = wxID_HIGHEST + 2 + vrID_VIEWERTOC_BASE;
const int vrID_POPUP_PEN_COLOR = wxID_HIGHEST + 3 + vrID_VIEWERTOC_BASE;
const int vrID_POPUP_BRUSH_COLOR = wxID_HIGHEST + 4 + vrID_VIEWERTOC_BASE;
const int vrID_POPUP_DRAWING_WIDTH = wxID_HIGHEST + 5 + vrID_VIEWERTOC_BASE;
const int vrID_POPUP_BRUSH_SOLID = wxID_HIGHEST + 6 + vrID_VIEWERTOC_BASE;
const int vrID_POPUP_BRUSH_TRANSPARENT = wxID_HIGHEST + 7 + vrID_VIEWERTOC_BASE;
const int vrID_POPUP_BRUSH_BDIAGONAL = wxID_HIGHEST + 8 + vrID_VIEWERTOC_BASE;
const int vrID_POPUP_GROUP_ADD = wxID_HIGHEST + 9 + vrID_VIEWERTOC_BASE;
const int vrID_POPUP_GROUP_RENAME = wxID_HIGHEST + 10 + vrID_VIEWERTOC_BASE;
const int vrID_POPUP_GROUP_REMOVE = wxID_HIGHEST + 11 + vrID_VIEWERTOC_BASE;
const int vrID_POPUP_PROPERTIES = wxID_HIGHEST + 12 + vrID_VIEWERTOC_BASE;

class vrViewerTOC {
  private:
    bool m_freezeStatus;
    vrViewerLayerManager* m_viewerManager;

  protected:
    virtual wxMenu* CreateContextualMenu(vrRenderer* renderer, bool usegroup = false);

    virtual void SymbologyModified();

    void ReloadData();

    inline vrViewerLayerManager* GetViewerLayerManager() const;

    inline const bool IsFreezed() const;

    bool SetColorPen(int itemindex);

    bool SetWidth(int itemindex);

    bool SetBrushStyle(int itemindex, int menuid);

    bool SetColorBrush(int itemindex);

    // Add "Properties..." at the end of the menu returned by CreateContextualMenu(), after the items of the application
    void AppendPropertiesMenu(wxMenu* menu);

    void ShowProperties(int itemindex);

  public:
    vrViewerTOC();

    virtual ~vrViewerTOC();

    virtual bool Add(int index, vrRenderer* renderer) = 0;

    virtual bool Move(long oldpos, long newpos) = 0;

    virtual bool Remove(int index) = 0;

    virtual int GetSelection() = 0;

    virtual bool SetEditStyle(int index) {
        return false;
    }

    virtual bool SetNormalStyle(int index) {
        return false;
    }

    virtual void FreezeBegin();

    virtual void FreezeEnd();

    void SetViewerLayerManager(vrViewerLayerManager* value);

    virtual wxControl* GetControl() = 0;
};

inline vrViewerLayerManager* vrViewerTOC::GetViewerLayerManager() const {
    return m_viewerManager;
}

inline const bool vrViewerTOC::IsFreezed() const {
    return m_freezeStatus;
}

/************************************ vrViewerTOCList **********************************************/
class vrViewerTOCList : public vrViewerTOC {
  private:
    // weak references: the control is a child window, it may be destroyed with its parent before the TOC
    wxWeakRef<wxCheckListBox> m_checkList;

    void OnMouseRightDown(wxMouseEvent& event);

    void OnMouseWheel(wxMouseEvent& event);

    void OnSetColorPen(wxCommandEvent& event);

    void OnSetColorBrush(wxCommandEvent& event);

    void OnSetTransparency(wxCommandEvent& event);

    void OnSetWidth(wxCommandEvent& event);

    void OnSetBrushStyle(wxCommandEvent& event);

    void OnProperties(wxCommandEvent& event);

    void OnVisibleStatusChanged(wxCommandEvent& event);

  public:
    vrViewerTOCList(wxWindow* parent, wxWindowID id, const wxPoint& pos = wxDefaultPosition,
                    const wxSize& size = wxDefaultSize, int n = 0, const wxString choices[] = nullptr, long style = 0);

    virtual ~vrViewerTOCList();

    virtual bool Add(int index, vrRenderer* renderer);

    virtual bool Move(long oldpos, long newpos);

    virtual bool Remove(int index);

    virtual int GetSelection();

    virtual wxControl* GetControl();
};

/************************************ vrViewerTOCTreeData ******************************************/
enum vrVIEWERTOC_TREEDATA_TYPES {
    vrTREEDATA_TYPE_INVALID = -1,
    vrTREEDATA_TYPE_LAYER = 0,
    vrTREEDATA_TYPE_LEGEND,
    vrTREEDATA_TYPE_GROUP
};

// icon of an item (group or type of layer)
enum vrVIEWERTOC_IMAGES_TYPES {
    vrVIEWERTOC_IMAGE_GROUP = 0,
    vrVIEWERTOC_IMAGE_POINT,
    vrVIEWERTOC_IMAGE_LINE,
    vrVIEWERTOC_IMAGE_POLYGON,
    vrVIEWERTOC_IMAGE_RASTER,
    vrVIEWERTOC_IMAGE_ELEVATION,
    vrVIEWERTOC_IMAGE_COLTOP,
    vrVIEWERTOC_IMAGE_WMS
};

// check box of an item, displayed before the icon (state image of the wxTreeCtrl)
enum vrVIEWERTOC_STATES_TYPES {
    vrVIEWERTOC_STATE_VISIBLE = 0,
    vrVIEWERTOC_STATE_HIDDEN
};

class vrViewerTOCTreeData : public wxTreeItemData {
  public:
    vrViewerTOCTreeData();

    virtual ~vrViewerTOCTreeData();

    vrVIEWERTOC_TREEDATA_TYPES m_itemType;
    // renderer of a layer item (nullptr for groups). Layers are identified by their renderer, not by their name:
    // several layers may have the same display name.
    vrRenderer* m_renderer;
};

/************************************ vrViewerTOCNode **********************************************/
// Description of a tree item (layer or group), used to save and restore the groups of a vrViewerTOCTree.
struct vrViewerTOCNode {
    vrVIEWERTOC_TREEDATA_TYPES m_itemType = vrTREEDATA_TYPE_INVALID;
    vrRenderer* m_renderer = nullptr;         // layers only, not owned
    wxString m_name;                          // groups only
    bool m_visible = true;                    // groups only, the visibility of a layer belongs to its renderer
    bool m_expanded = false;                  // groups only
    std::vector<vrViewerTOCNode> m_children;  // groups only
};

/************************************ vrViewerTOCTree **********************************************/
class vrViewerTOCTree : public vrViewerTOC {
  private:
    wxWeakRef<wxTreeCtrl> m_tree;
    wxTreeItemId m_rootNode;
    bool m_useGroupMenu;
    wxVector<wxBitmapBundle> m_images;

    wxTreeItemId _IndexToTree(wxTreeItemId root, const wxString& searchtext, vrVIEWERTOC_TREEDATA_TYPES searchtype);

    int _TreeToIndex(wxTreeItemId treeitem, vrVIEWERTOC_TREEDATA_TYPES searchtype);

    wxTreeItemId _RendererToTree(wxTreeItemId root, vrRenderer* renderer);

    wxTreeItemId _IndexToLayerItem(int index);

    bool _IsDescendant(wxTreeItemId item, wxTreeItemId ancestor);

    void _InitBitmapList();

    void _SetItemState(wxTreeItemId item, bool visible);

    void _FillTreeList(wxTreeItemId root, wxArrayTreeItemIds& array);

    void _CopyTreeItems(wxTreeItemId origin, wxTreeItemId destination, bool isRoot = true);

    void _MoveLayer(wxTreeItemId origin, wxTreeItemId destination);

    void _MoveToEnd(wxTreeItemId origin);

    wxTreeItemId _InsertAfter(wxTreeItemId parent, wxTreeItemId previous, const wxString& text, int image, bool visible,
                              vrViewerTOCTreeData* data);

    vrViewerTOCNode _GetNode(wxTreeItemId item);

    wxTreeItemId _InsertNode(wxTreeItemId parent, wxTreeItemId previous, const vrViewerTOCNode& node);

    vrViewerTOCNode _FilterNode(const vrViewerTOCNode& node, std::vector<vrRenderer*>& remaining);

    void _RemoveGroup(wxTreeItemId group);

    void _SetVisible(wxTreeItemId item, bool visible);

    bool _IsVisible(wxTreeItemId item);

    bool _UpdateHiddenByGroup(wxTreeItemId root, bool hidden);

    void _ReorderFromTree();

    void OnMouseDown(wxMouseEvent& event);

    void OnItemRightDown(wxTreeEvent& event);

    void OnMouseRightDown(wxMouseEvent& event);

    void OnSetColorPen(wxCommandEvent& event);

    void OnSetColorBrush(wxCommandEvent& event);

    void OnSetBrushStyle(wxCommandEvent& event);

    void OnProperties(wxCommandEvent& event);

    void OnSetTransparency(wxCommandEvent& event);

    void OnSetWidth(wxCommandEvent& event);

    void OnNewGroup(wxCommandEvent& event);

    void OnRenameGroup(wxCommandEvent& event);

    void OnRemoveGroup(wxCommandEvent& event);

    // dragging functions
    wxTreeItemId m_dragItemID;

    void OnDragStart(wxTreeEvent& event);

    void OnDragStop(wxTreeEvent& event);

    void OnEditStart(wxTreeEvent& event);

    void OnEditStop(wxTreeEvent& event);

  protected:
    // menu of a group, or of the empty area of the tree (ongroup is false).
    // CreateContextualMenu() is only called for the layers.
    virtual wxMenu* CreateGroupContextualMenu(bool ongroup);

    // index of the icon of a layer: one of vrVIEWERTOC_IMAGES_TYPES, or an index returned by AddLayerImage().
    // May be derived to use other icons.
    virtual int GetLayerImage(vrRenderer* renderer);

    // add an icon for the layers (16 x 16), returns its index
    int AddLayerImage(const wxBitmapBundle& image);

  public:
    vrViewerTOCTree(wxWindow* parent, wxWindowID id, const wxPoint& pos = wxDefaultPosition,
                    const wxSize& size = wxDefaultSize,
                    long style = wxTR_DEFAULT_STYLE | wxTR_HIDE_ROOT | wxTR_TWIST_BUTTONS | wxTR_NO_LINES |
                                 wxTR_EDIT_LABELS);

    virtual ~vrViewerTOCTree();

    virtual bool Add(int index, vrRenderer* renderer);

    virtual bool Move(long oldpos, long newpos);

    virtual bool Remove(int index);

    virtual int GetSelection();

    virtual wxControl* GetControl();

    virtual bool SetEditStyle(int index);

    virtual bool SetNormalStyle(int index);

    bool AddGroup(const wxString& name);

    // remove all the groups, their layers are kept in the same order
    void ClearGroups();

    // layers and groups, in the tree order
    std::vector<vrViewerTOCNode> GetStructure();

    // rebuild the tree and reorder the layers accordingly. Layers that aren't in the structure are added at the end,
    // renderers that aren't in the viewer layer manager are ignored.
    void SetStructure(const std::vector<vrViewerTOCNode>& structure);

    void SetUseGroupMenu(bool value) {
        m_useGroupMenu = value;
    }
};

#endif
