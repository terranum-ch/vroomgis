#include "vrhillshade_dlg.h"

///////////////////////////////////////////////////////////////////////////

vrHillshadeDlg::vrHillshadeDlg(wxWindow* parent, wxWindowID id, const wxString& title, const wxPoint& pos,
                               const wxSize& size, long style)
    : wxDialog(parent, id, title, pos, size, style) {
    _create_controls();

    // Connect Events
    this->Bind(wxEVT_CHECKBOX, &vrHillshadeDlg::on_combined_shading, this, m_ctrl_combined_shading->GetId());
    this->Bind(wxEVT_CHECKBOX, &vrHillshadeDlg::on_igor_shading, this, m_ctrl_igor_shading->GetId());
}

// Combined and Igor shadings are mutually exclusive
void vrHillshadeDlg::on_combined_shading(wxCommandEvent& event) {
    if (event.IsChecked()) {
        m_ctrl_igor_shading->SetValue(false);
    }
    _update_controls();
}

void vrHillshadeDlg::on_igor_shading(wxCommandEvent& event) {
    if (event.IsChecked()) {
        m_ctrl_combined_shading->SetValue(false);
    }
    _update_controls();
}

void vrHillshadeDlg::_update_controls() {
    // Igor shading doesn't use the altitude of the light
    m_ctrl_altitude->Enable(!m_ctrl_igor_shading->GetValue());
}

bool vrHillshadeDlg::TransferDataFromWindow() {
    if (m_ctrl_input_dem->GetPath().IsEmpty()) {
        wxMessageBox(_("Select the input DEM."), GetTitle(), wxOK | wxICON_ERROR, this);
        return false;
    }
    wxFileName input = m_ctrl_input_dem->GetFileName();
    input.MakeAbsolute();
    if (!input.FileExists()) {
        wxMessageBox(wxString::Format(_("'%s' doesn't exist."), input.GetFullPath()), GetTitle(), wxOK | wxICON_ERROR,
                     this);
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

    if (input.SameAs(output)) {
        wxMessageBox(_("The output file must be different from the input file."), GetTitle(), wxOK | wxICON_ERROR,
                     this);
        return false;
    }
    // asked here because the path may be typed, or completed with the extension
    if (output.FileExists() &&
        wxMessageBox(wxString::Format(_("'%s' already exists. Replace it?"), output.GetFullName()), GetTitle(),
                     wxYES_NO | wxNO_DEFAULT | wxICON_WARNING, this) != wxYES) {
        return false;
    }

    m_input = input;
    m_output = output;
    m_options.azimuth = m_ctrl_azimuth->GetValue();
    m_options.altitude = m_ctrl_altitude->GetValue();
    m_options.vertical_exaggeration = m_ctrl_vertical_exaggeration->GetValue();
    m_options.algorithm = m_ctrl_choice_algorithm->GetSelection() == 1
                              ? vrDEMOperations::GradientAlgorithm::ZevenbergenThorne
                              : vrDEMOperations::GradientAlgorithm::Horn;
    m_options.mode = vrDEMOperations::HillshadeMode::Standard;
    if (m_ctrl_combined_shading->GetValue()) {
        m_options.mode = vrDEMOperations::HillshadeMode::Combined;
    } else if (m_ctrl_igor_shading->GetValue()) {
        m_options.mode = vrDEMOperations::HillshadeMode::Igor;
    }
    return true;
}

void vrHillshadeDlg::_create_controls() {
    this->SetSizeHints(wxDefaultSize, wxDefaultSize);

    wxBoxSizer* bSizer3;
    bSizer3 = new wxBoxSizer(wxVERTICAL);

    wxStaticBoxSizer* sbSizer3;
    sbSizer3 = new wxStaticBoxSizer(new wxStaticBox(this, wxID_ANY, _("Input")), wxVERTICAL);

    m_ctrl_input_dem = new wxFilePickerCtrl(sbSizer3->GetStaticBox(), wxID_ANY, wxEmptyString, _("Select an input DEM"),
                                            _("*.*"), wxDefaultPosition, wxSize(400, -1),
                                            wxFLP_FILE_MUST_EXIST | wxFLP_OPEN | wxFLP_USE_TEXTCTRL);
    sbSizer3->Add(m_ctrl_input_dem, 0, wxALL | wxEXPAND, 5);

    bSizer3->Add(sbSizer3, 0, wxALL | wxEXPAND, 5);

    wxStaticBoxSizer* sbSizer4;
    sbSizer4 = new wxStaticBoxSizer(new wxStaticBox(this, wxID_ANY, _("Settings")), wxVERTICAL);

    wxFlexGridSizer* fgSizer1;
    fgSizer1 = new wxFlexGridSizer(0, 2, 0, 0);
    fgSizer1->AddGrowableCol(1);
    fgSizer1->SetFlexibleDirection(wxBOTH);
    fgSizer1->SetNonFlexibleGrowMode(wxFLEX_GROWMODE_SPECIFIED);

    wxStaticText* m_staticText1;
    m_staticText1 = new wxStaticText(sbSizer4->GetStaticBox(), wxID_ANY, _("Azimuth:"), wxDefaultPosition,
                                     wxDefaultSize, 0);
    m_staticText1->Wrap(-1);
    fgSizer1->Add(m_staticText1, 0, wxALL | wxALIGN_CENTER_VERTICAL, 5);

    m_ctrl_azimuth = new wxSpinCtrl(sbSizer4->GetStaticBox(), wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize,
                                    wxSP_ARROW_KEYS, 0, 360, 315);
    fgSizer1->Add(m_ctrl_azimuth, 0, wxALL | wxEXPAND | wxALIGN_CENTER_VERTICAL, 5);

    wxStaticText* m_staticText2;
    m_staticText2 = new wxStaticText(sbSizer4->GetStaticBox(), wxID_ANY, _("Altitude:"), wxDefaultPosition,
                                     wxDefaultSize, 0);
    m_staticText2->Wrap(-1);
    fgSizer1->Add(m_staticText2, 0, wxALL | wxALIGN_CENTER_VERTICAL, 5);

    m_ctrl_altitude = new wxSpinCtrl(sbSizer4->GetStaticBox(), wxID_ANY, wxEmptyString, wxDefaultPosition,
                                     wxDefaultSize, wxSP_ARROW_KEYS, 1, 90, 45);
    fgSizer1->Add(m_ctrl_altitude, 0, wxALL | wxALIGN_CENTER_VERTICAL | wxEXPAND, 5);

    wxStaticText* m_staticText4;
    m_staticText4 = new wxStaticText(sbSizer4->GetStaticBox(), wxID_ANY, _("Vertical exaggeration:"), wxDefaultPosition,
                                     wxDefaultSize, 0);
    m_staticText4->Wrap(-1);
    fgSizer1->Add(m_staticText4, 0, wxALL | wxALIGN_CENTER_VERTICAL, 5);

    m_ctrl_vertical_exaggeration = new wxSpinCtrl(sbSizer4->GetStaticBox(), wxID_ANY, wxEmptyString, wxDefaultPosition,
                                                  wxDefaultSize, wxSP_ARROW_KEYS, 1, 10, 1);
    fgSizer1->Add(m_ctrl_vertical_exaggeration, 0, wxALL | wxEXPAND | wxALIGN_CENTER_VERTICAL, 5);

    wxStaticText* m_staticText5;
    m_staticText5 = new wxStaticText(sbSizer4->GetStaticBox(), wxID_ANY, _("Gradient algorithm:"), wxDefaultPosition,
                                     wxDefaultSize, 0);
    m_staticText5->Wrap(-1);
    fgSizer1->Add(m_staticText5, 0, wxALL | wxALIGN_CENTER_VERTICAL, 5);

    wxString m_ctrl_choice_algorithmChoices[] = {_("Horn (better for rough terrain)"),
                                                 _("ZevenbergenThorne (for gentle slopes)")};
    int m_ctrl_choice_algorithmNChoices = sizeof(m_ctrl_choice_algorithmChoices) / sizeof(wxString);
    m_ctrl_choice_algorithm = new wxChoice(sbSizer4->GetStaticBox(), wxID_ANY, wxDefaultPosition, wxDefaultSize,
                                           m_ctrl_choice_algorithmNChoices, m_ctrl_choice_algorithmChoices, 0);
    m_ctrl_choice_algorithm->SetSelection(0);
    fgSizer1->Add(m_ctrl_choice_algorithm, 0, wxALL | wxEXPAND | wxALIGN_CENTER_VERTICAL, 5);

    wxStaticText* m_staticText6;
    m_staticText6 = new wxStaticText(sbSizer4->GetStaticBox(), wxID_ANY, _("Combined shading:"), wxDefaultPosition,
                                     wxDefaultSize, 0);
    m_staticText6->Wrap(-1);
    fgSizer1->Add(m_staticText6, 0, wxALL | wxALIGN_CENTER_VERTICAL, 5);

    m_ctrl_combined_shading = new wxCheckBox(sbSizer4->GetStaticBox(), wxID_ANY,
                                             _("blends slope shading and oblique hillshading so flat areas stay white"),
                                             wxDefaultPosition, wxDefaultSize, 0);
    fgSizer1->Add(m_ctrl_combined_shading, 0, wxALL | wxALIGN_CENTER_VERTICAL, 5);

    wxStaticText* m_staticText8;
    m_staticText8 = new wxStaticText(sbSizer4->GetStaticBox(), wxID_ANY, _("Igor shading:"), wxDefaultPosition,
                                     wxDefaultSize, 0);
    m_staticText8->Wrap(-1);
    fgSizer1->Add(m_staticText8, 0, wxALL | wxALIGN_CENTER_VERTICAL, 5);

    m_ctrl_igor_shading = new wxCheckBox(sbSizer4->GetStaticBox(), wxID_ANY, _("Reduces gray tones on flat terrain"),
                                         wxDefaultPosition, wxDefaultSize, 0);
    fgSizer1->Add(m_ctrl_igor_shading, 0, wxALL | wxALIGN_CENTER_VERTICAL, 5);

    sbSizer4->Add(fgSizer1, 1, wxEXPAND, 5);

    bSizer3->Add(sbSizer4, 1, wxEXPAND | wxALL, 5);

    wxStaticBoxSizer* sbSizer5;
    sbSizer5 = new wxStaticBoxSizer(new wxStaticBox(this, wxID_ANY, _("Output")), wxVERTICAL);

    m_ctrl_output_dem = new wxFilePickerCtrl(sbSizer5->GetStaticBox(), wxID_ANY, wxEmptyString, _("Output hillshade"),
                                             _("GeoTIFF (*.tif)|*.tif;*.tiff"), wxDefaultPosition, wxDefaultSize,
                                             wxFLP_SAVE | wxFLP_USE_TEXTCTRL);
    sbSizer5->Add(m_ctrl_output_dem, 0, wxALL | wxEXPAND, 5);

    bSizer3->Add(sbSizer5, 0, wxEXPAND | wxALL, 5);

    wxStdDialogButtonSizer* m_sdbSizer2;
    wxButton* m_sdbSizer2OK;
    wxButton* m_sdbSizer2Cancel;
    m_sdbSizer2 = new wxStdDialogButtonSizer();
    m_sdbSizer2OK = new wxButton(this, wxID_OK);
    m_sdbSizer2->AddButton(m_sdbSizer2OK);
    m_sdbSizer2Cancel = new wxButton(this, wxID_CANCEL);
    m_sdbSizer2->AddButton(m_sdbSizer2Cancel);
    m_sdbSizer2->Realize();

    bSizer3->Add(m_sdbSizer2, 0, wxEXPAND | wxALL, 5);

    this->SetSizer(bSizer3);
    this->Layout();
    bSizer3->Fit(this);

    this->Centre(wxBOTH);
}

vrHillshadeDlg::~vrHillshadeDlg() {}
