#include "vrdemmerge_dlg.h"

#include <wx/arrstr.h>
#include <wx/clipbrd.h>
#include <wx/dataobj.h>
#include <wx/event.h>
#include <wx/thread.h>

vrDEMMergeDlg::vrDEMMergeDlg(wxWindow* parent, wxWindowID id, const wxString& title, const wxPoint& pos,
                             const wxSize& size, long style)
    : wxDialog(parent, id, title, pos, size, style) {
    _create_controls();

    // Connect Events
    this->Bind(wxEVT_BUTTON, &vrDEMMergeDlg::on_clipboard_paste, this, m_btn_paste->GetId());
    this->Bind(wxEVT_BUTTON, &vrDEMMergeDlg::on_clear_list, this, m_btn_clear_list->GetId());
}

void vrDEMMergeDlg::on_clipboard_paste(wxCommandEvent& event) {
    if (!wxTheClipboard->Open()) {
        wxLogError(_("Unable to open the clipboard"));
        return;
    }

    wxArrayString files;
    if (wxTheClipboard->IsSupported(wxDF_FILENAME)) {
        wxFileDataObject file_data;
        wxTheClipboard->GetData(file_data);
        files = file_data.GetFilenames();
    } else {
        wxLogError(_("No files in the clipboard"));
    }
    wxTheClipboard->Close();
    _add_files(files);
}

void vrDEMMergeDlg::_add_files(const wxArrayString& files) {
    const size_t max_messages = 10;  // keep the message box readable
    wxString messages;
    size_t rejected = 0;
    {
        wxBusyCursor busy;
        for (const auto& file : files) {
            if (m_operations.AddFile(wxFileName(file))) {
                m_ctrl_input_dem_list->Append(file);
                continue;
            }
            if (rejected++ < max_messages) {
                messages += wxString::Format("\n\n%s: %s", wxFileName(file).GetFullName(), m_operations.GetLastError());
            }
        }
    }
    if (rejected == 0) {
        return;
    }
    if (rejected > max_messages) {
        messages += "\n\n...";
    }
    wxMessageBox(wxString::Format(_("%zu file(s) can't be added:"), rejected) + messages, GetTitle(),
                 wxOK | wxICON_ERROR, this);
}

bool vrDEMMergeDlg::TransferDataFromWindow() {
    if (m_operations.GetCount() == 0) {
        wxMessageBox(_("Add at least one DEM to the list."), GetTitle(), wxOK | wxICON_ERROR, this);
        return false;
    }

    if (m_ctrl_output_dem->GetPath().IsEmpty()) {
        wxMessageBox(_("Select the output file."), GetTitle(), wxOK | wxICON_ERROR, this);
        return false;
    }
    wxFileName output = m_ctrl_output_dem->GetFileName();
    const wxString extension = output.GetExt().Lower();
    if (extension != "tif" && extension != "tiff") {
        output.SetFullName(output.GetFullName() + ".tif");
    }
    output.MakeAbsolute();

    if (m_operations.Contains(output)) {
        wxMessageBox(_("The output file must be different from the input files."), GetTitle(), wxOK | wxICON_ERROR,
                     this);
        return false;
    }
    // asked here because the path may be typed, or completed with the extension
    if (output.FileExists() &&
        wxMessageBox(wxString::Format(_("'%s' already exists. Replace it?"), output.GetFullName()), GetTitle(),
                     wxYES_NO | wxNO_DEFAULT | wxICON_WARNING, this) != wxYES) {
        return false;
    }
    if (!m_operations.IsGridAligned() &&
        wxMessageBox(_("The pixels of the files aren't aligned on the same grid. Merging them moves some elevations by "
                       "up to half a pixel. Continue?"),
                     GetTitle(), wxYES_NO | wxICON_WARNING, this) != wxYES) {
        return false;
    }

    m_output = output;
    return true;
}

void vrDEMMergeDlg::on_clear_list(wxCommandEvent& event) {
    m_ctrl_input_dem_list->Clear();
    m_operations.Clear();
}

void vrDEMMergeDlg::_create_controls() {
    this->SetSizeHints(wxDefaultSize, wxDefaultSize);

    wxBoxSizer* bSizer1;
    bSizer1 = new wxBoxSizer(wxVERTICAL);

    wxStaticBoxSizer* sbSizer1;
    sbSizer1 = new wxStaticBoxSizer(new wxStaticBox(this, wxID_ANY, _("Input")), wxVERTICAL);

    m_ctrl_input_dem_list = new wxListBox(sbSizer1->GetStaticBox(), wxID_ANY, wxDefaultPosition, wxSize(400, 300), 0,
                                          NULL, 0);
    sbSizer1->Add(m_ctrl_input_dem_list, 1, wxALL | wxEXPAND, 5);

    wxBoxSizer* bSizer2;
    bSizer2 = new wxBoxSizer(wxHORIZONTAL);

    m_btn_paste = new wxButton(sbSizer1->GetStaticBox(), wxID_ANY, _("Paste from clipboard"), wxDefaultPosition,
                               wxDefaultSize, 0);
    bSizer2->Add(m_btn_paste, 0, wxALL, 5);

    bSizer2->Add(0, 0, 1, wxEXPAND, 5);

    m_btn_clear_list = new wxButton(sbSizer1->GetStaticBox(), wxID_ANY, _("Clear"), wxDefaultPosition, wxDefaultSize,
                                    0);
    bSizer2->Add(m_btn_clear_list, 0, wxALL, 5);

    sbSizer1->Add(bSizer2, 0, wxEXPAND, 5);

    bSizer1->Add(sbSizer1, 1, wxEXPAND | wxALL, 5);

    wxStaticBoxSizer* sbSizer2;
    sbSizer2 = new wxStaticBoxSizer(new wxStaticBox(this, wxID_ANY, _("Output")), wxVERTICAL);

    m_ctrl_output_dem = new wxFilePickerCtrl(sbSizer2->GetStaticBox(), wxID_ANY, wxEmptyString, _("Select a file"),
                                             _("GeoTIFF (*.tif)|*.tif;*.tiff"), wxDefaultPosition, wxDefaultSize,
                                             wxFLP_SAVE | wxFLP_USE_TEXTCTRL);
    sbSizer2->Add(m_ctrl_output_dem, 0, wxALL | wxEXPAND, 5);

    bSizer1->Add(sbSizer2, 0, wxEXPAND | wxALL, 5);

    wxStdDialogButtonSizer* m_sdbSizer1;
    wxButton* m_sdbSizer1OK;
    wxButton* m_sdbSizer1Cancel;
    m_sdbSizer1 = new wxStdDialogButtonSizer();
    m_sdbSizer1OK = new wxButton(this, wxID_OK);
    m_sdbSizer1->AddButton(m_sdbSizer1OK);
    m_sdbSizer1Cancel = new wxButton(this, wxID_CANCEL);
    m_sdbSizer1->AddButton(m_sdbSizer1Cancel);
    m_sdbSizer1->Realize();

    bSizer1->Add(m_sdbSizer1, 0, wxEXPAND | wxALL, 5);

    this->SetSizer(bSizer1);
    this->Layout();
    bSizer1->Fit(this);

    this->Centre(wxBOTH);
}
