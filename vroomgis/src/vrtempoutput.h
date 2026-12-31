#ifndef _VR_TEMP_OUTPUT_H_
#define _VR_TEMP_OUTPUT_H_

// wxWidgets include
#include "wx/wxprec.h"
#ifndef WX_PRECOMP
#include <wx/wx.h>
#endif
#include <wx/filename.h>

// Temporary file written next to a raster to create, and renamed once it is complete: an existing output isn't lost if
// something fails. The temporary file is removed by the destructor if Commit() wasn't called or failed.
// GDAL datasets using the temporary file must be closed before Commit() and before the destructor.
class vrTempOutput {
  public:
    explicit vrTempOutput(const wxFileName& output);
    ~vrTempOutput();
    vrTempOutput(const vrTempOutput&) = delete;
    vrTempOutput& operator=(const vrTempOutput&) = delete;

    const wxString& GetPath() const {
        return m_temp_path;
    }

    // Replaces the output, and its side car files, by the temporary file
    bool Commit();

  private:
    wxString m_output_path;
    wxString m_temp_path;
};

#endif  // _VR_TEMP_OUTPUT_H_
