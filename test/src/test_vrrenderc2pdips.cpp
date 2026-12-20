/***************************************************************************
 TEST_vrRenderVectorC2PDipsc2pdips.h
 -------------------
 copyright            : (C) 2009 CREALP Lucien Schreiber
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

#include "vrrendervectorc2p.h"
#include "wx/wxprec.h"

TEST(RenderVectorC2PDips, RenderBasic) {
    vrRenderVectorC2PDips myRenderDips;
    EXPECT_EQ(myRenderDips.GetType(), vrRENDER_VECTOR_C2P_DIPS);
}

TEST(RenderVectorC2PDips, RenderDefaultColour) {
    vrRenderVectorC2PDips myRenderDips(*wxRED, 2);
    EXPECT_TRUE(myRenderDips.GetDipColour(10) == *wxRED);
    EXPECT_TRUE(myRenderDips.AddDipColour(*wxBLUE, 10, true));
    EXPECT_TRUE(myRenderDips.GetDipColour(10) == *wxBLUE);
    EXPECT_TRUE(myRenderDips.GetDipColour(10) == *wxBLUE);
}

// alpha of a colour for a transparency in percent (as vrRender::GetTransparencyChar)
static int ExpectedAlpha(int transparency) {
    return 255 - transparency * 255 / 100;
}

TEST(RenderVectorC2PDips, TransparencyResetsColourCache) {
    vrRenderVectorC2PDips myRenderDips(*wxRED, 2);
    EXPECT_TRUE(myRenderDips.AddDipColour(*wxBLUE, 10, true));
    EXPECT_EQ(myRenderDips.GetDipColour(10).Alpha(), 255);  // cached

    myRenderDips.SetTransparency(50);
    // the cached colour used to keep the previous transparency
    EXPECT_EQ(myRenderDips.GetDipColour(10).Alpha(), ExpectedAlpha(myRenderDips.GetTransparency()));
    EXPECT_EQ(myRenderDips.GetDipColour(10).Blue(), 255);
    // default colour (family not found) with the transparency too
    EXPECT_EQ(myRenderDips.GetDipColour(99).Alpha(), ExpectedAlpha(myRenderDips.GetTransparency()));
    EXPECT_EQ(myRenderDips.GetDipColour(99).Red(), 255);
}

TEST(RenderVectorC2PPoly, TransparencyResetsColourCache) {
    vrRenderVectorC2PPoly myRenderPoly(*wxRED);
    EXPECT_TRUE(myRenderPoly.AddPolyColour(*wxGREEN, 3));
    EXPECT_EQ(myRenderPoly.GetPolyColour(3).Alpha(), 255);  // cached

    myRenderPoly.SetTransparency(80);
    EXPECT_EQ(myRenderPoly.GetPolyColour(3).Alpha(), ExpectedAlpha(myRenderPoly.GetTransparency()));
    EXPECT_EQ(myRenderPoly.GetPolyColour(99).Alpha(), ExpectedAlpha(myRenderPoly.GetTransparency()));
}

TEST(RenderVectorC2PDips, SerializeResetsColourCache) {
    vrRenderVectorC2PDips myRenderDips(*wxRED, 2);
    EXPECT_EQ(myRenderDips.GetDipColour(0), *wxRED);  // cached

    vrRenderVectorC2PDips mySource(*wxGREEN, 2);
    mySource.SetTransparency(50);
    vrSerialize myOut;
    ASSERT_TRUE(mySource.Serialize(myOut));

    vrSerialize myIn(myOut.GetString());
    ASSERT_TRUE(myRenderDips.Serialize(myIn));
    EXPECT_EQ(myRenderDips.GetTransparency(), 50);
    EXPECT_EQ(myRenderDips.GetDipColour(0).Green(), 255);
    EXPECT_EQ(myRenderDips.GetDipColour(0).Red(), 0);
    EXPECT_EQ(myRenderDips.GetDipColour(0).Alpha(), ExpectedAlpha(myRenderDips.GetTransparency()));
}
