#include "vrlayerinfo_dlg.h"

#include <wx/clipbrd.h>
#include <wx/dataobj.h>

#include <algorithm>

vrLayerInfoDlg::vrLayerInfoDlg(wxWindow* parent, const vrLayerInfo& info, wxWindowID id, const wxString& title,
                               const wxPoint& pos, const wxSize& size, long style)
    : wxDialog(parent, id, title, pos, size, style),
      m_items(info.GetItems()) {
    _create_controls();

    // Connect Events
    this->Bind(wxEVT_BUTTON, &vrLayerInfoDlg::on_copy, this, m_btn_copy->GetId());
}

wxString vrLayerInfoDlg::GetText() const {
    wxString text;
    for (const auto& item : m_items) {
        text += item.first + "\t" + item.second + "\n";
    }
    return text;
}

void vrLayerInfoDlg::on_copy(wxCommandEvent& event) {
    wxClipboardLocker locker;
    if (!locker) {
        wxLogError(_("Unable to open the clipboard"));
        return;
    }
    wxTheClipboard->SetData(new wxTextDataObject(GetText()));
}

void vrLayerInfoDlg::_create_controls() {
    wxBoxSizer* sizer = new wxBoxSizer(wxVERTICAL);

    m_ctrl_list = new wxListCtrl(this, wxID_ANY, wxDefaultPosition, FromDIP(wxSize(550, 300)),
                                 wxLC_REPORT | wxLC_SINGLE_SEL);
    m_ctrl_list->AppendColumn(_("Property"));
    m_ctrl_list->AppendColumn(_("Value"));
    for (const auto& item : m_items) {
        const long row = m_ctrl_list->InsertItem(m_ctrl_list->GetItemCount(), item.first);
        m_ctrl_list->SetItem(row, 1, item.second);
    }
    const int name_width = FromDIP(140);
    m_ctrl_list->SetColumnWidth(0, name_width);
    m_ctrl_list->SetColumnWidth(1, wxLIST_AUTOSIZE);
    m_ctrl_list->SetColumnWidth(1, std::max(m_ctrl_list->GetColumnWidth(1), FromDIP(380)));
    sizer->Add(m_ctrl_list, 1, wxALL | wxEXPAND, 5);

    wxBoxSizer* button_sizer = new wxBoxSizer(wxHORIZONTAL);
    m_btn_copy = new wxButton(this, wxID_ANY, _("Copy to clipboard"));
    button_sizer->Add(m_btn_copy, 0, wxALL, 5);
    button_sizer->AddStretchSpacer();
    wxButton* btn_close = new wxButton(this, wxID_CLOSE);
    button_sizer->Add(btn_close, 0, wxALL, 5);
    sizer->Add(button_sizer, 0, wxEXPAND, 5);

    SetEscapeId(wxID_CLOSE);  // the Close button and the Escape key close the dialog
    SetAffirmativeId(wxID_CLOSE);
    btn_close->SetDefault();

    SetSizerAndFit(sizer);
    Centre(wxBOTH);
}
