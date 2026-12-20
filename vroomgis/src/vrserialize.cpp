/***************************************************************************
 vrserialize.cpp
 for serializating object in a simple way
 -------------------
 copyright            : (C) 2010 CREALP Lucien Schreiber
 email                : lucien.schreiber at crealp dot vs dot ch
 ***************************************************************************/

/***************************************************************************
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 ***************************************************************************/

#include "vrserialize.h"

// serializing data out
vrSerialize::vrSerialize() {
    m_outdirection = true;
    m_ok = true;
    m_stream = _T("");
}

// serializing data in
vrSerialize::vrSerialize(wxString stream) {
    m_outdirection = false;
    m_ok = true;
    m_stream = stream;
    m_divStream.SetString(m_stream, vrSERIAL_MAINSEP);
}

bool vrSerialize::CanRead() {
    if (m_outdirection) {
        wxLogError(_("Error, stream is in writing mode"));
        return false;
    }

    if (m_stream.IsEmpty()) {
        wxLogWarning(_("Nothing to read, stream empty"));
        return false;
    }
    return true;
}

void vrSerialize::WriteInt(int value) {
    if (CanStore()) {
        m_stream.Append(wxString::Format(_T("%d"), value));
    }
}

int vrSerialize::ReadInt(const wxString& part) {
    long lvalue = 0;
    if (!part.ToLong(&lvalue)) {
        wxLogError(_("Error trying to convert string to integer"));
        m_ok = false;
    }

    return lvalue;
}

// The separator can't be part of a value: '%' and '|' are encoded as %25 and %7C.
wxString vrSerialize::Escape(const wxString& value) {
    wxString myValue(value);
    myValue.Replace("%", "%25");
    myValue.Replace(vrSERIAL_MAINSEP, "%7C");
    return myValue;
}

wxString vrSerialize::Unescape(const wxString& value) {
    wxString myValue(value);
    myValue.Replace("%7C", vrSERIAL_MAINSEP);
    myValue.Replace("%25", "%");
    return myValue;
}

bool vrSerialize::ReadStream(wxString& part) {
    if (CanRead()) {
        if (m_divStream.HasMoreTokens()) {
            part = m_divStream.GetNextToken();
            return true;
        }
    }
    part = wxEmptyString;
    m_ok = false;
    return false;
}

vrSerialize& vrSerialize::operator<<(bool value) {
    if (CanStore()) {
        WriteInt((int)value);
        AddSeparator();
    }
    return *this;
}

vrSerialize& vrSerialize::operator<<(const wxString& value) {
    if (CanStore()) {
        m_stream.Append(Escape(value));
        AddSeparator();
    }
    return *this;
}

vrSerialize& vrSerialize::operator<<(const wxChar* pvalue) {
    return *this << wxString(pvalue);
}

vrSerialize& vrSerialize::operator<<(wxColour value) {
    if (CanStore()) {
        m_stream.Append(value.GetAsString(wxC2S_CSS_SYNTAX));
        AddSeparator();
    }
    return *this;
}

vrSerialize& vrSerialize::operator<<(wxFont value) {
    if (CanStore()) {
        m_stream.Append(Escape(value.GetNativeFontInfoDesc()));
        AddSeparator();
    }
    return *this;
}

vrSerialize& vrSerialize::operator<<(int value) {
    if (CanStore()) {
        WriteInt(value);
        AddSeparator();
    }
    return *this;
}

vrSerialize& vrSerialize::operator>>(bool& value) {
    wxString partstream = wxEmptyString;
    if (ReadStream(partstream)) {
        value = false;
        if (ReadInt(partstream) > 0) {
            value = true;
        }
    }
    return *this;
}

vrSerialize& vrSerialize::operator>>(wxString& value) {
    wxString partstream = wxEmptyString;
    if (ReadStream(partstream)) {
        value = Unescape(partstream);
    }
    return *this;
}

vrSerialize& vrSerialize::operator>>(wxColour& value) {
    wxString partstream = wxEmptyString;
    if (ReadStream(partstream)) {
        wxColour tmpcol(partstream);
        if (tmpcol.IsOk()) {
            value = tmpcol;
        } else {
            m_ok = false;
        }
    }
    return *this;
}

vrSerialize& vrSerialize::operator>>(wxFont& value) {
    wxString partstream = wxEmptyString;
    if (ReadStream(partstream)) {
        // TODO: This message is needed, otherwise crash in release mode (Mac) ?
        wxLogMessage("font steam = " + partstream);
        wxFont tmpfont(Unescape(partstream));
        if (tmpfont.IsOk()) {
            value = tmpfont;
        } else {
            m_ok = false;
        }
    }
    return *this;
}

vrSerialize& vrSerialize::operator>>(int& value) {
    wxString partstream = wxEmptyString;
    if (ReadStream(partstream)) {
        value = ReadInt(partstream);
    }
    return *this;
}

vrSerialize& vrSerialize::operator>>(wxBrushStyle& value) {
    wxString partstream = wxEmptyString;
    if (ReadStream(partstream)) {
        value = (wxBrushStyle)ReadInt(partstream);
    }
    return *this;
}

bool vrSerialize::IsStoring() {
    return m_outdirection;
}
