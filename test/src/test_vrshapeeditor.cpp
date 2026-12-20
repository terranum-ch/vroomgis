/***************************************************************************
 test_vrshapeeditor.cpp
 Testing the shape editors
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
#include "vrshapeeditor.h"
// clang-format on

TEST(ShapeEditorPolygon, TooFewVertex) {
    FakevrViewerDisplay myDisplay;
    vrShapeEditorPolygon myEditor(&myDisplay);
    EXPECT_TRUE(myEditor.AddVertex(wxPoint2DDouble(0, 0)));
    EXPECT_TRUE(myEditor.AddVertex(wxPoint2DDouble(10, 0)));
    EXPECT_TRUE(myEditor.GetGeometryRef() == nullptr);

    // the edited line is kept
    EXPECT_TRUE(myEditor.AddVertex(wxPoint2DDouble(10, 10)));
    EXPECT_TRUE(myEditor.GetGeometryRef() != nullptr);
}

TEST(ShapeEditorPolygon, GetGeometryRefKeepsEditing) {
    FakevrViewerDisplay myDisplay;
    vrShapeEditorPolygon myEditor(&myDisplay);
    EXPECT_TRUE(myEditor.AddVertex(wxPoint2DDouble(0, 0)));
    EXPECT_TRUE(myEditor.AddVertex(wxPoint2DDouble(10, 0)));
    EXPECT_TRUE(myEditor.AddVertex(wxPoint2DDouble(10, 10)));

    // the polygon is owned by the editor (don't delete it). The ring is closed: 3 vertex + 1.
    OGRGeometry* myGeom = myEditor.GetGeometryRef();
    ASSERT_TRUE(myGeom != nullptr);
    EXPECT_EQ(wkbFlatten(myGeom->getGeometryType()), wkbPolygon);
    EXPECT_EQ(static_cast<OGRPolygon*>(myGeom)->getExteriorRing()->getNumPoints(), 4);
    EXPECT_DOUBLE_EQ(static_cast<OGRPolygon*>(myGeom)->get_Area(), 50.0);

    // the edited line is still there (it used to be destroyed): editing can go on
    ASSERT_TRUE(myEditor.m_geometry != nullptr);
    EXPECT_EQ(static_cast<OGRLineString*>(myEditor.m_geometry)->getNumPoints(), 3);
    EXPECT_TRUE(myEditor.AddVertex(wxPoint2DDouble(0, 10)));

    // a second call gives the updated polygon (the previous one is deleted by the editor)
    myGeom = myEditor.GetGeometryRef();
    ASSERT_TRUE(myGeom != nullptr);
    EXPECT_EQ(static_cast<OGRPolygon*>(myGeom)->getExteriorRing()->getNumPoints(), 5);
    EXPECT_DOUBLE_EQ(static_cast<OGRPolygon*>(myGeom)->get_Area(), 100.0);
}
