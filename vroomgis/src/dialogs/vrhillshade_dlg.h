#ifndef _VR_HILLSHADE_DLG_H_
#define _VR_HILLSHADE_DLG_H_

// wxWidgets include
#include "wx/wxprec.h"
#ifndef WX_PRECOMP
#include <wx/wx.h>
#endif

#include <wx/filename.h>
#include <wx/filepicker.h>
#include <wx/spinctrl.h>

#include "vrdemoperations.h"

///////////////////////////////////////////////////////////////////////////////
/// Class vrHillshadeDlg
///////////////////////////////////////////////////////////////////////////////
class vrHillshadeDlg : public wxDialog {
  private:
    wxFileName m_input;
    wxFileName m_output;
    vrDEMOperations::HillshadeOptions m_options;

    void _update_controls();

  protected:
    wxFilePickerCtrl* m_ctrl_input_dem;
    wxSpinCtrl* m_ctrl_azimuth;
    wxSpinCtrl* m_ctrl_altitude;
    wxSpinCtrl* m_ctrl_vertical_exaggeration;
    wxChoice* m_ctrl_choice_algorithm;
    wxCheckBox* m_ctrl_combined_shading;
    wxCheckBox* m_ctrl_igor_shading;
    wxFilePickerCtrl* m_ctrl_output_dem;

    void _create_controls();

  public:
    vrHillshadeDlg(wxWindow* parent, wxWindowID id = wxID_ANY, const wxString& title = _("Hillshade"),
                   const wxPoint& pos = wxDefaultPosition, const wxSize& size = wxDefaultSize,
                   long style = wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER);

    ~vrHillshadeDlg();

    void on_combined_shading(wxCommandEvent& event);
    void on_igor_shading(wxCommandEvent& event);

    // Checks the input and output files when the user clicks OK
    bool TransferDataFromWindow() override;

    // Valid once the user has clicked OK
    const wxFileName& GetInput() const {
        return m_input;
    }
    const wxFileName& GetOutput() const {
        return m_output;
    }
    const vrDEMOperations::HillshadeOptions& GetOptions() const {
        return m_options;
    }
};

#endif
