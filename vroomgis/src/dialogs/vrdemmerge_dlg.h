#ifndef _VR_DEM_MERGE_DLG_H_
#define _VR_DEM_MERGE_DLG_H_

// wxWidgets include
#include "wx/wxprec.h"
#ifndef WX_PRECOMP
#include <wx/wx.h>
#endif
#include <wx/filename.h>
#include <wx/filepicker.h>

#include "vrdemoperations.h"

class vrDEMMergeDlg : public wxDialog {
  private:
    vrDEMOperations m_operations;
    wxFileName m_output;

    void _create_controls();
    void _add_files(const wxArrayString& files);

  protected:
    wxListBox* m_ctrl_input_dem_list;
    wxButton* m_btn_paste;
    wxButton* m_btn_clear_list;
    wxFilePickerCtrl* m_ctrl_output_dem;

  public:
    vrDEMMergeDlg(wxWindow* parent, wxWindowID id = wxID_ANY, const wxString& title = _("Merge DEM"),
                  const wxPoint& pos = wxDefaultPosition, const wxSize& size = wxDefaultSize,
                  long style = wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER);

    void on_clipboard_paste(wxCommandEvent& event);
    void on_clear_list(wxCommandEvent& event);

    // Checks the input and output files when the user clicks OK
    bool TransferDataFromWindow() override;

    // Checked input files, ready to be merged into GetOutput()
    vrDEMOperations& GetOperations() {
        return m_operations;
    }
    const wxFileName& GetOutput() const {
        return m_output;
    }
};

#endif  // _VR_DEM_MERGE_DLG_H_
