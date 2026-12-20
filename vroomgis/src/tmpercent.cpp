/***************************************************************************
 tmpercent.cpp
 For computing percent value (progress dialog)
 -------------------
 copyright            : (C) 2007 CREALP Lucien Schreiber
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

// comment doxygen

#include "tmpercent.h"

tmPercent::tmPercent() {
    InitMemberValue();
}

tmPercent::~tmPercent() {}

tmPercent::tmPercent(long value) {
    InitMemberValue();
    Create(value);
}

void tmPercent::Create(long value) {
    m_totalValue = value;
    m_increment = m_totalValue / 100;
}

void tmPercent::InitMemberValue() {
    m_inited = false;
    m_totalValue = 0;
    m_actualValue = 0;
    m_previousPercent = 0;
    m_increment = 0.0;
}

void tmPercent::SetValue(long actualvalue) {
    m_actualValue = actualvalue;
}

bool tmPercent::IsNewStep() {
    int iActualPercent = (int)GetPercent();
    if (iActualPercent > m_previousPercent) {
        m_previousPercent = iActualPercent;
        return true;
    }

    return false;
}

int tmPercent::GetPercent() {
    // nothing to do (or not created): done
    if (m_totalValue <= 0 || m_actualValue >= m_totalValue) {
        return 100;
    }
    if (m_actualValue <= 0) {
        return 0;
    }

    // 64 bits: m_actualValue * 100 overflows an int above ~21 millions
    return (int)((long long)m_actualValue * 100 / m_totalValue);
}