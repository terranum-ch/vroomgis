/***************************************************************************
 test_vrdisplaytool.cpp
 Testing the display tools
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
#include "fake_vrviewerdisplay.h"
#include "vrdisplaytool.h"
// clang-format on

static wxMouseEvent CreateMouseEvent(wxEventType type, const wxPoint& pos, bool leftdown) {
    wxMouseEvent myEvent(type);
    myEvent.SetPosition(pos);
    myEvent.SetLeftDown(leftdown);
    return myEvent;
}

TEST(DisplayToolPan, MouseDownWithoutBitmap) {
    // nothing is displayed (no layer, or all layers hidden): the display has no bitmap
    FakevrViewerDisplay myDisplay;
    ASSERT_TRUE(myDisplay.GetBitmapRef() == nullptr);

    vrDisplayToolPan myTool(&myDisplay);

    // used to dereference the null bitmap
    EXPECT_FALSE(myTool.MouseDown(CreateMouseEvent(wxEVT_LEFT_DOWN, wxPoint(10, 10), true)));

    // no pan started: moving and releasing the mouse do nothing (and send no message)
    EXPECT_FALSE(myTool.MouseMove(CreateMouseEvent(wxEVT_MOTION, wxPoint(20, 20), true)));
    EXPECT_FALSE(myTool.MouseUp(CreateMouseEvent(wxEVT_LEFT_UP, wxPoint(20, 20), false)));
}

TEST(DisplayToolPan, MouseDownTwiceWithBitmap) {
    FakevrViewerDisplay myDisplay;
    // owned and deleted by the display
    myDisplay.m_bmp = new wxBitmap(100, 50);

    vrDisplayToolPan myTool(&myDisplay);
    EXPECT_TRUE(myTool.MouseDown(CreateMouseEvent(wxEVT_LEFT_DOWN, wxPoint(10, 10), true)));
    ASSERT_TRUE(myTool.m_panBitmap != nullptr);
    EXPECT_EQ(myTool.m_panBitmap->GetSize(), wxSize(100, 50));
    EXPECT_EQ(myTool.m_point, wxPoint(10, 10));

    // mouse up lost (e.g. capture lost): a second mouse down starts a new pan
    EXPECT_TRUE(myTool.MouseDown(CreateMouseEvent(wxEVT_LEFT_DOWN, wxPoint(30, 40), true)));
    ASSERT_TRUE(myTool.m_panBitmap != nullptr);
    EXPECT_EQ(myTool.m_point, wxPoint(30, 40));

    // the pan bitmap is deleted with the tool (pan not finished)
}
