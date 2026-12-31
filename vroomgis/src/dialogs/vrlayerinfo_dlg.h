#ifndef _VR_LAYER_INFO_DLG_H_
#define _VR_LAYER_INFO_DLG_H_

// wxWidgets include
#include "wx/wxprec.h"
#ifndef WX_PRECOMP
#include <wx/wx.h>
#endif
#include <wx/listctrl.h>

#include "vrlayerinfo.h"

// Displays the description of a layer, read only
class vrLayerInfoDlg : public wxDialog {
  private:
    vrLayerInfo::Items m_items;

    void _create_controls();

  protected:
    wxListCtrl* m_ctrl_list;
    wxButton* m_btn_copy;

  public:
    vrLayerInfoDlg(wxWindow* parent, const vrLayerInfo& info, wxWindowID id = wxID_ANY,
                   const wxString& title = _("Layer properties"), const wxPoint& pos = wxDefaultPosition,
                   const wxSize& size = wxDefaultSize, long style = wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER);

    // One line per item: name, tabulation, value
    wxString GetText() const;

    void on_copy(wxCommandEvent& event);
};

#endif  // _VR_LAYER_INFO_DLG_H_
