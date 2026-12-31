#include "vrreproject_dlg.h"

#include <cmath>

namespace {

// Common systems, the first one is the default output. Any other EPSG code can be typed by the user.
const char* const kCommonSRS[] = {"EPSG:2056", "EPSG:21781", "EPSG:4326",  "EPSG:3857",  "EPSG:3035",
                                  "EPSG:2154", "EPSG:25832", "EPSG:32631", "EPSG:32632", "EPSG:32633"};

// Ask for a confirmation above this size (uncompressed)
constexpr double kLargeOutputBytes = 4e9;

wxArrayString GetSRSChoices() {
    wxArrayString choices;
    for (const char* srs : kCommonSRS) {
        choices.Add(srs);
    }
    choices.Add(_("Other EPSG code..."));
    return choices;
}

}  // namespace

vrReprojectDlg::vrReprojectDlg(wxWindow* parent, wxWindowID id, const wxString& title, const wxPoint& pos,
                               const wxSize& size, long style)
    : wxDialog(parent, id, title, pos, size, style) {
    _create_controls();
    _update_srs_names();
    _update_resolution();

    // Connect Events
    this->Bind(wxEVT_FILEPICKER_CHANGED, &vrReprojectDlg::on_input_changed, this, m_ctrl_input->GetId());
    this->Bind(wxEVT_CHOICE, &vrReprojectDlg::on_src_srs, this, m_ctrl_src_srs->GetId());
    this->Bind(wxEVT_CHOICE, &vrReprojectDlg::on_dst_srs, this, m_ctrl_dst_srs->GetId());
    this->Bind(wxEVT_CHECKBOX, &vrReprojectDlg::on_auto_resolution, this, m_ctrl_auto_res->GetId());
}

void vrReprojectDlg::on_input_changed(wxFileDirPickerEvent& event) {
    _load_input();
}

void vrReprojectDlg::on_src_srs(wxCommandEvent& event) {
    if (_ask_epsg(m_ctrl_src_srs, m_src_selection)) {
        m_src_selection = m_ctrl_src_srs->GetSelection();
        _update_srs_names();
        _update_resolution();
    }
}

void vrReprojectDlg::on_dst_srs(wxCommandEvent& event) {
    if (_ask_epsg(m_ctrl_dst_srs, m_dst_selection)) {
        m_dst_selection = m_ctrl_dst_srs->GetSelection();
        _update_srs_names();
        _update_resolution();
    }
}

void vrReprojectDlg::on_auto_resolution(wxCommandEvent& event) {
    _update_resolution();
}

void vrReprojectDlg::_load_input() {
    // the first item is the projection of the previous file
    if (m_input_valid && !m_input_info.srs.IsEmpty()) {
        m_ctrl_src_srs->Delete(0);
    }
    m_src_selection = wxNOT_FOUND;
    m_input_valid = false;
    m_input_info = vrReprojection::RasterInfo();

    wxString text;
    // this function is called for each character if the path is typed
    const wxFileName file = m_ctrl_input->GetFileName();
    if (file.FileExists()) {
        wxBusyCursor busy;
        m_input_valid = m_reprojection.ReadInfo(file, m_input_info);
        if (m_input_valid) {
            text = wxString::Format(_("%d x %d pixels, %d band(s), %s"), m_input_info.width, m_input_info.height,
                                    m_input_info.bands, wxString::FromUTF8(GDALGetDataTypeName(m_input_info.type)));
            if (m_input_info.pixel_width > 0) {
                text += wxString::Format(_(", pixel size: %.4g x %.4g %s"), m_input_info.pixel_width,
                                         m_input_info.pixel_height, vrReprojection::GetSRSUnit(m_input_info.srs));
            }
        } else {
            text = m_reprojection.GetLastError();
        }
    }
    m_txt_input_info->SetLabelText(_("Info:") + " " + text);
    m_txt_input_info->SetToolTip(text);

    if (m_input_valid && !m_input_info.srs.IsEmpty()) {
        const char* authority = m_input_info.srs.GetAuthorityName(nullptr);
        const char* code = m_input_info.srs.GetAuthorityCode(nullptr);
        wxString name = _("From file");
        if (authority != nullptr && code != nullptr) {
            name += wxString::Format(" (%s:%s)", wxString::FromUTF8(authority), wxString::FromUTF8(code));
        }
        m_ctrl_src_srs->Insert(name, 0);
        m_src_selection = 0;
    }
    m_ctrl_src_srs->SetSelection(m_src_selection);

    // colours of a table can't be interpolated
    const bool has_color_table = m_input_valid && m_input_info.has_color_table;
    if (has_color_table) {
        m_ctrl_resampling->SetSelection(static_cast<int>(vrReprojection::Resampling::Nearest));
    } else if (!m_ctrl_resampling->IsEnabled()) {
        m_ctrl_resampling->SetSelection(static_cast<int>(vrReprojection::Resampling::Cubic));
    }
    m_ctrl_resampling->Enable(!has_color_table);

    _update_srs_names();
    _update_resolution();
}

// Asks for the code if the last item of the list is selected. Returns false if the selection isn't modified.
bool vrReprojectDlg::_ask_epsg(wxChoice* choice, int previous_selection) {
    const int other = static_cast<int>(choice->GetCount()) - 1;
    if (choice->GetSelection() != other) {
        return true;
    }

    wxTextEntryDialog dialog(this, _("EPSG code of the projection (e.g. 2056):"), _("Other EPSG code"));
    while (dialog.ShowModal() == wxID_OK) {
        OGRSpatialReference srs;
        if (!vrReprojection::ParseEPSG(dialog.GetValue(), srs)) {
            wxMessageBox(
                wxString::Format(_("'%s' isn't the EPSG code of a projected or geographic system."), dialog.GetValue()),
                GetTitle(), wxOK | wxICON_ERROR, this);
            continue;
        }
        wxString code = dialog.GetValue().Strip(wxString::both).Upper();
        code.StartsWith("EPSG:", &code);
        const wxString name = "EPSG:" + code;
        int item = choice->FindString(name);
        if (item == wxNOT_FOUND) {
            item = choice->Insert(name, other);
        }
        choice->SetSelection(item);
        return true;
    }
    choice->SetSelection(previous_selection);
    return false;
}

void vrReprojectDlg::_get_src_srs(OGRSpatialReference& srs) const {
    srs.Clear();
    if (m_input_valid && !m_input_info.srs.IsEmpty() && m_src_selection == 0) {
        srs = m_input_info.srs;
    } else if (m_src_selection != wxNOT_FOUND) {
        vrReprojection::ParseEPSG(m_ctrl_src_srs->GetString(m_src_selection), srs);
    }
}

void vrReprojectDlg::_get_dst_srs(OGRSpatialReference& srs) const {
    srs.Clear();
    if (m_dst_selection != wxNOT_FOUND) {
        vrReprojection::ParseEPSG(m_ctrl_dst_srs->GetString(m_dst_selection), srs);
    }
}

// The resolution is left to 0 (automatic)
vrReprojection::Options vrReprojectDlg::_get_options() const {
    vrReprojection::Options options;
    _get_src_srs(options.src_srs);
    _get_dst_srs(options.dst_srs);
    options.resampling = static_cast<vrReprojection::Resampling>(m_ctrl_resampling->GetSelection());
    return options;
}

void vrReprojectDlg::_update_srs_names() {
    OGRSpatialReference srs;
    _get_src_srs(srs);
    wxString name;
    if (!srs.IsEmpty()) {
        name = vrReprojection::GetSRSName(srs);
    } else if (m_input_valid) {
        name = _("Not defined in the file, select it");
    }
    m_txt_src_srs_name->SetLabelText(name);
    m_txt_src_srs_name->SetToolTip(name);

    _get_dst_srs(srs);
    name = vrReprojection::GetSRSName(srs);
    m_txt_dst_srs_name->SetLabelText(name);
    m_txt_dst_srs_name->SetToolTip(name);
    Layout();
}

void vrReprojectDlg::_update_resolution() {
    const bool automatic = m_ctrl_auto_res->GetValue();
    m_ctrl_resolution->Enable(!automatic);

    const vrReprojection::Options options = _get_options();
    const wxString unit = vrReprojection::GetSRSUnit(options.dst_srs);
    const bool unit_changed = unit != m_unit;
    m_unit = unit;
    m_txt_res_unit->SetLabelText(unit);
    if (!automatic && !unit_changed && !m_ctrl_resolution->IsEmpty()) {
        return;
    }

    wxString value;
    vrReprojection::OutputInfo output;
    if (m_input_valid && !options.src_srs.IsEmpty()) {
        wxBusyCursor busy;
        if (m_reprojection.GetOutputInfo(m_input_info.file, options, output)) {
            value = wxString::FromUTF8(CPLSPrintf("%.8g", output.pixel_width));
        }
    }
    m_ctrl_resolution->ChangeValue(value);
}

bool vrReprojectDlg::TransferDataFromWindow() {
    if (m_ctrl_input->GetPath().IsEmpty()) {
        wxMessageBox(_("Select the input file."), GetTitle(), wxOK | wxICON_ERROR, this);
        return false;
    }
    if (!m_ctrl_input->GetFileName().FileExists()) {
        wxMessageBox(wxString::Format(_("'%s' doesn't exist."), m_ctrl_input->GetPath()), GetTitle(),
                     wxOK | wxICON_ERROR, this);
        return false;
    }
    if (!m_input_valid) {
        vrReprojection::RasterInfo info;
        m_reprojection.ReadInfo(m_ctrl_input->GetFileName(), info);
        wxMessageBox(m_reprojection.GetLastError(), GetTitle(), wxOK | wxICON_ERROR, this);
        return false;
    }

    vrReprojection::Options options = _get_options();
    if (!m_ctrl_auto_res->GetValue()) {
        wxString text = m_ctrl_resolution->GetValue().Strip(wxString::both);
        text.Replace(",", ".");
        if (!text.ToCDouble(&options.resolution) || !std::isfinite(options.resolution) || options.resolution <= 0) {
            wxMessageBox(_("The pixel size must be a number greater than 0."), GetTitle(), wxOK | wxICON_ERROR, this);
            return false;
        }
    }

    if (m_ctrl_output->GetPath().IsEmpty()) {
        wxMessageBox(_("Select the output file."), GetTitle(), wxOK | wxICON_ERROR, this);
        return false;
    }
    wxFileName output = m_ctrl_output->GetFileName();
    const wxString extension = output.GetExt().Lower();
    if (extension != "tif" && extension != "tiff") {
        output.SetFullName(output.GetFullName() + ".tif");
    }
    output.MakeAbsolute();
    if (m_input_info.file.SameAs(output)) {
        wxMessageBox(_("The output file must be different from the input file."), GetTitle(), wxOK | wxICON_ERROR,
                     this);
        return false;
    }

    // also checks that the projections are compatible with the file
    vrReprojection::OutputInfo output_info;
    if (!m_reprojection.GetOutputInfo(m_input_info.file, options, output_info)) {
        wxMessageBox(m_reprojection.GetLastError(), GetTitle(), wxOK | wxICON_ERROR, this);
        return false;
    }
    if (output_info.bytes > kLargeOutputBytes &&
        wxMessageBox(wxString::Format(_("The output is very large: %d x %d pixels, %.1f GB before compression. "
                                        "Continue?"),
                                      output_info.width, output_info.height, output_info.bytes / 1e9),
                     GetTitle(), wxYES_NO | wxNO_DEFAULT | wxICON_WARNING, this) != wxYES) {
        return false;
    }
    // asked here because the path may be typed, or completed with the extension
    if (output.FileExists() &&
        wxMessageBox(wxString::Format(_("'%s' already exists. Replace it?"), output.GetFullName()), GetTitle(),
                     wxYES_NO | wxNO_DEFAULT | wxICON_WARNING, this) != wxYES) {
        return false;
    }

    m_output = output;
    m_options = options;
    m_add_to_display = m_ctrl_add->GetValue();
    return true;
}

// Designed with wxFormBuilder: docs/analysis/gui/ctreproject.fbp
void vrReprojectDlg::_create_controls() {
    this->SetSizeHints(wxDefaultSize, wxDefaultSize);

    wxBoxSizer* bSizer1;
    bSizer1 = new wxBoxSizer(wxVERTICAL);

    wxStaticBoxSizer* sbSizer1;
    sbSizer1 = new wxStaticBoxSizer(new wxStaticBox(this, wxID_ANY, _("Input")), wxVERTICAL);

    m_ctrl_input = new wxFilePickerCtrl(sbSizer1->GetStaticBox(), wxID_ANY, wxEmptyString, _("Select a file"), _("*.*"),
                                        wxDefaultPosition, wxSize(500, -1), wxFLP_DEFAULT_STYLE | wxFLP_USE_TEXTCTRL);
    sbSizer1->Add(m_ctrl_input, 0, wxALL | wxEXPAND, 5);

    m_txt_input_info = new wxStaticText(sbSizer1->GetStaticBox(), wxID_ANY, _("Info:"), wxDefaultPosition,
                                        wxDefaultSize, wxST_ELLIPSIZE_END | wxST_NO_AUTORESIZE);
    sbSizer1->Add(m_txt_input_info, 0, wxALL | wxEXPAND, 5);

    wxBoxSizer* bSizer2;
    bSizer2 = new wxBoxSizer(wxHORIZONTAL);

    wxStaticText* m_staticText3;
    m_staticText3 = new wxStaticText(sbSizer1->GetStaticBox(), wxID_ANY, _("Input proj:"));
    bSizer2->Add(m_staticText3, 0, wxALL | wxALIGN_CENTER_VERTICAL, 5);

    m_ctrl_src_srs = new wxChoice(sbSizer1->GetStaticBox(), wxID_ANY, wxDefaultPosition, wxDefaultSize,
                                  GetSRSChoices());
    m_ctrl_src_srs->SetSelection(m_src_selection);
    bSizer2->Add(m_ctrl_src_srs, 1, wxALL | wxALIGN_CENTER_VERTICAL, 5);

    m_txt_src_srs_name = new wxStaticText(sbSizer1->GetStaticBox(), wxID_ANY, wxEmptyString, wxDefaultPosition,
                                          wxDefaultSize, wxST_ELLIPSIZE_END | wxST_NO_AUTORESIZE);
    bSizer2->Add(m_txt_src_srs_name, 1, wxALL | wxALIGN_CENTER_VERTICAL, 5);

    sbSizer1->Add(bSizer2, 1, wxEXPAND, 5);

    bSizer1->Add(sbSizer1, 0, wxEXPAND | wxALL, 5);

    wxStaticBoxSizer* sbSizer2;
    sbSizer2 = new wxStaticBoxSizer(new wxStaticBox(this, wxID_ANY, _("Options")), wxVERTICAL);

    wxBoxSizer* bSizer3;
    bSizer3 = new wxBoxSizer(wxHORIZONTAL);

    wxStaticText* m_staticText4;
    m_staticText4 = new wxStaticText(sbSizer2->GetStaticBox(), wxID_ANY, _("Output proj:"));
    bSizer3->Add(m_staticText4, 0, wxALL | wxALIGN_CENTER_VERTICAL, 5);

    m_ctrl_dst_srs = new wxChoice(sbSizer2->GetStaticBox(), wxID_ANY, wxDefaultPosition, wxDefaultSize,
                                  GetSRSChoices());
    m_ctrl_dst_srs->SetSelection(m_dst_selection);
    bSizer3->Add(m_ctrl_dst_srs, 1, wxALL | wxALIGN_CENTER_VERTICAL, 5);

    m_txt_dst_srs_name = new wxStaticText(sbSizer2->GetStaticBox(), wxID_ANY, wxEmptyString, wxDefaultPosition,
                                          wxDefaultSize, wxST_ELLIPSIZE_END | wxST_NO_AUTORESIZE);
    bSizer3->Add(m_txt_dst_srs_name, 1, wxALL | wxALIGN_CENTER_VERTICAL, 5);

    sbSizer2->Add(bSizer3, 0, wxEXPAND, 5);

    wxFlexGridSizer* fgSizer1;
    fgSizer1 = new wxFlexGridSizer(0, 2, 0, 0);
    fgSizer1->AddGrowableCol(1);
    fgSizer1->SetFlexibleDirection(wxBOTH);
    fgSizer1->SetNonFlexibleGrowMode(wxFLEX_GROWMODE_SPECIFIED);

    wxStaticText* m_staticText6;
    m_staticText6 = new wxStaticText(sbSizer2->GetStaticBox(), wxID_ANY, _("Automatic resolution:"));
    fgSizer1->Add(m_staticText6, 0, wxALL | wxALIGN_CENTER_VERTICAL, 5);

    m_ctrl_auto_res = new wxCheckBox(sbSizer2->GetStaticBox(), wxID_ANY, wxEmptyString);
    m_ctrl_auto_res->SetValue(true);
    fgSizer1->Add(m_ctrl_auto_res, 0, wxALL | wxEXPAND, 5);

    wxStaticText* m_staticText7;
    m_staticText7 = new wxStaticText(sbSizer2->GetStaticBox(), wxID_ANY, _("Pixel size:"));
    fgSizer1->Add(m_staticText7, 0, wxALL | wxALIGN_CENTER_VERTICAL, 5);

    m_ctrl_resolution = new wxTextCtrl(sbSizer2->GetStaticBox(), wxID_ANY);
    fgSizer1->Add(m_ctrl_resolution, 0, wxALL | wxEXPAND, 5);

    wxStaticText* m_staticText8;
    m_staticText8 = new wxStaticText(sbSizer2->GetStaticBox(), wxID_ANY, _("Units:"));
    fgSizer1->Add(m_staticText8, 0, wxALL, 5);

    m_txt_res_unit = new wxStaticText(sbSizer2->GetStaticBox(), wxID_ANY, wxEmptyString);
    fgSizer1->Add(m_txt_res_unit, 0, wxALL, 5);

    wxStaticText* m_staticText10;
    m_staticText10 = new wxStaticText(sbSizer2->GetStaticBox(), wxID_ANY, _("Method:"));
    fgSizer1->Add(m_staticText10, 0, wxALL | wxALIGN_CENTER_VERTICAL, 5);

    // same order as vrReprojection::Resampling
    wxArrayString methods;
    methods.Add(_("Nearest"));
    methods.Add(_("Bilinear"));
    methods.Add(_("Cubic"));
    methods.Add(_("Average"));
    m_ctrl_resampling = new wxComboBox(sbSizer2->GetStaticBox(), wxID_ANY, wxEmptyString, wxDefaultPosition,
                                       wxDefaultSize, methods, wxCB_READONLY);
    m_ctrl_resampling->SetSelection(static_cast<int>(vrReprojection::Resampling::Cubic));
    fgSizer1->Add(m_ctrl_resampling, 0, wxALL, 5);

    sbSizer2->Add(fgSizer1, 1, wxEXPAND, 5);

    bSizer1->Add(sbSizer2, 0, wxEXPAND | wxALL, 5);

    wxStaticBoxSizer* sbSizer3;
    sbSizer3 = new wxStaticBoxSizer(new wxStaticBox(this, wxID_ANY, _("Output")), wxVERTICAL);

    // no wxFLP_OVERWRITE_PROMPT: TransferDataFromWindow() asks before replacing a file
    m_ctrl_output = new wxFilePickerCtrl(sbSizer3->GetStaticBox(), wxID_ANY, wxEmptyString, _("Select a file"),
                                         _("GeoTIFF (*.tif)|*.tif;*.tiff"), wxDefaultPosition, wxDefaultSize,
                                         wxFLP_SAVE | wxFLP_USE_TEXTCTRL);
    sbSizer3->Add(m_ctrl_output, 0, wxALL | wxEXPAND, 5);

    m_ctrl_add = new wxCheckBox(sbSizer3->GetStaticBox(), wxID_ANY, _("Add to display"));
    m_ctrl_add->SetValue(true);
    sbSizer3->Add(m_ctrl_add, 0, wxALL, 5);

    bSizer1->Add(sbSizer3, 0, wxEXPAND | wxALL, 5);

    wxStdDialogButtonSizer* m_sdbSizer1;
    wxButton* m_sdbSizer1OK;
    wxButton* m_sdbSizer1Cancel;
    m_sdbSizer1 = new wxStdDialogButtonSizer();
    m_sdbSizer1OK = new wxButton(this, wxID_OK, _("Reproject"));
    m_sdbSizer1->AddButton(m_sdbSizer1OK);
    m_sdbSizer1Cancel = new wxButton(this, wxID_CANCEL);
    m_sdbSizer1->AddButton(m_sdbSizer1Cancel);
    m_sdbSizer1->Realize();

    bSizer1->Add(m_sdbSizer1, 0, wxEXPAND | wxALL, 5);

    this->SetSizer(bSizer1);
    this->Layout();
    bSizer1->Fit(this);
    SetMinSize(GetSize());

    this->Centre(wxBOTH);
}
