/***************************************************************************
 test_tmpercent.cpp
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

#include "tmpercent.h"

TEST(Percent, Basic) {
    tmPercent myPercent(200);
    myPercent.SetValue(50);
    EXPECT_EQ(myPercent.GetPercent(), 25);
    myPercent.SetValue(300);
    EXPECT_EQ(myPercent.GetPercent(), 100);
}

TEST(Percent, ZeroTotal) {
    // used to divide by zero
    tmPercent myPercent(0);
    EXPECT_EQ(myPercent.GetPercent(), 100);
    tmPercent myNotCreated;
    EXPECT_EQ(myNotCreated.GetPercent(), 100);
}

TEST(Percent, LargeValues) {
    // value * 100 used to overflow an int above ~21 millions
    tmPercent myPercent(100000000);
    myPercent.SetValue(50000000);
    EXPECT_EQ(myPercent.GetPercent(), 50);
}
