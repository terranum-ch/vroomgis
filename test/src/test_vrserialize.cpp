/***************************************************************************
 test_vrserialize.cpp
 -------------------
 copyright            : (C) 2026 CREALP Lucien Schreiber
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

#include <gtest/gtest.h>

// test_param.h first: it makes private members accessible
#include "test_param.h"
// clang-format off
#include "vrrendercoltop.h"
#include "vrserialize.h"
// clang-format on

TEST(Serialize, StringWithSeparator) {
    vrSerialize myOut;
    wxString myText("a|b%7C%c");
    myOut << myText;  // used to be ambiguous (operator<<(wxString) and operator<<(const wxString&))
    myOut << 42;

    vrSerialize myIn(myOut.GetString());
    wxString myReadText;
    int myReadInt = 0;
    myIn >> myReadText;
    myIn >> myReadInt;
    // the separator used to split the string in two values
    EXPECT_EQ(myReadText, myText);
    EXPECT_EQ(myReadInt, 42);
    EXPECT_TRUE(myIn.IsOk());
}

TEST(Serialize, ReadErrors) {
    vrSerialize myIn("notanumber|");
    int myValue = 0;
    myIn >> myValue;
    // used to be always true
    EXPECT_FALSE(myIn.IsOk());

    vrSerialize myShort("1|");
    int myA = 0, myB = 0;
    myShort >> myA;
    EXPECT_TRUE(myShort.IsOk());
    myShort >> myB;  // missing value
    EXPECT_FALSE(myShort.IsOk());
}

TEST(Serialize, RenderColtop) {
    vrRenderRasterColtop myRender;
    myRender.SetNorthAngle(30);
    myRender.SetColorInverted(true);
    myRender.SetLowerHemisphere(false);
    myRender.SetColorStretchMin(10);
    myRender.SetColorStretchMax(70);
    myRender.SetTransparency(20);

    vrSerialize myOut;
    // used to return false without storing anything
    ASSERT_TRUE(myRender.Serialize(myOut));

    vrRenderRasterColtop myRead;
    vrSerialize myIn(myOut.GetString());
    ASSERT_TRUE(myRead.Serialize(myIn));
    EXPECT_EQ(myRead.m_northAngle, myRender.m_northAngle);
    EXPECT_EQ(myRead.m_isColorInverted, true);
    EXPECT_EQ(myRead.m_isLowerHemisphere, false);
    EXPECT_EQ(myRead.m_colorStretchMin, 10);
    EXPECT_EQ(myRead.m_colorStretchMax, 70);
    EXPECT_EQ(myRead.GetTransparency(), 20);
}
