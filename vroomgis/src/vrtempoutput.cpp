#include "vrtempoutput.h"

vrTempOutput::vrTempOutput(const wxFileName& output)
    : m_output_path(output.GetFullPath()) {
    int i = 0;
    do {
        m_temp_path = wxString::Format("%s.part%d", m_output_path, i++);
    } while (wxFileExists(m_temp_path));
}

vrTempOutput::~vrTempOutput() {
    for (const char* suffix : {"", ".aux.xml"}) {
        if (wxFileExists(m_temp_path + suffix)) {
            wxRemoveFile(m_temp_path + suffix);
        }
    }
}

bool vrTempOutput::Commit() {
    if (!wxRenameFile(m_temp_path, m_output_path, true)) {
        return false;
    }
    // side car files of the replaced output don't describe the new one
    for (const char* suffix : {".aux.xml", ".ovr", ".msk"}) {
        if (wxFileExists(m_output_path + suffix)) {
            wxRemoveFile(m_output_path + suffix);
        }
    }
    if (wxFileExists(m_temp_path + ".aux.xml")) {
        wxRenameFile(m_temp_path + ".aux.xml", m_output_path + ".aux.xml", true);
    }
    return true;
}
