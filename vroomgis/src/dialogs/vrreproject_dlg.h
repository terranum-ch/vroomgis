#ifndef _VR_REPROJECT_DLG_H_
#define _VR_REPROJECT_DLG_H_

// wxWidgets include
#include "wx/wxprec.h"
#ifndef WX_PRECOMP
#include <wx/wx.h>
#endif
#include <wx/filename.h>
#include <wx/filepicker.h>

#include "vrreprojection.h"

class vrReprojectDlg : public wxDialog {
  private:
    vrReprojection m_reprojection;
    vrReprojection::RasterInfo m_input_info;
    bool m_input_valid = false;
    wxString m_unit;  // of the pixel size
    // selected items, restored if the user cancels "Other EPSG code..."
    int m_src_selection = wxNOT_FOUND;
    int m_dst_selection = 0;

    wxFileName m_output;
    vrReprojection::Options m_options;
    bool m_add_to_display = true;

    void _create_controls();
    void _load_input();
    bool _ask_epsg(wxChoice* choice, int previous_selection);
    // srs is empty if nothing is selected
    void _get_src_srs(OGRSpatialReference& srs) const;
    void _get_dst_srs(OGRSpatialReference& srs) const;
    vrReprojection::Options _get_options() const;
    void _update_srs_names();
    // Displays the pixel size computed by GDAL if it is automatic, or if the unit has changed
    void _update_resolution();

  protected:
    wxFilePickerCtrl* m_ctrl_input;
    wxStaticText* m_txt_input_info;
    wxChoice* m_ctrl_src_srs;
    wxStaticText* m_txt_src_srs_name;
    wxChoice* m_ctrl_dst_srs;
    wxStaticText* m_txt_dst_srs_name;
    wxCheckBox* m_ctrl_auto_res;
    wxTextCtrl* m_ctrl_resolution;
    wxStaticText* m_txt_res_unit;
    wxComboBox* m_ctrl_resampling;
    wxFilePickerCtrl* m_ctrl_output;
    wxCheckBox* m_ctrl_add;

  public:
    vrReprojectDlg(wxWindow* parent, wxWindowID id = wxID_ANY, const wxString& title = _("Reproject raster"),
                   const wxPoint& pos = wxDefaultPosition, const wxSize& size = wxDefaultSize,
                   long style = wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER);

    void on_input_changed(wxFileDirPickerEvent& event);
    void on_src_srs(wxCommandEvent& event);
    void on_dst_srs(wxCommandEvent& event);
    void on_auto_resolution(wxCommandEvent& event);

    // Checks the parameters when the user clicks OK
    bool TransferDataFromWindow() override;

    // Valid once the user has clicked OK
    const wxFileName& GetInput() const {
        return m_input_info.file;
    }
    const wxFileName& GetOutput() const {
        return m_output;
    }
    const vrReprojection::Options& GetOptions() const {
        return m_options;
    }
    bool IsAddedToDisplay() const {
        return m_add_to_display;
    }
};

#endif  // _VR_REPROJECT_DLG_H_
