/***************************************************************************
 test_setup.h
 Setup tests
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

#include "vrlayer.h"

// main.cpp starts a GUI application (wxEntryStart): don't initialise wxWidgets again here, a wxInitializer
// would tear the library down when it goes out of scope.
class Setup : public ::testing::Test {
  protected:
    void SetUp() override {
        ASSERT_TRUE(wxApp::CheckBuildOptions(WX_BUILD_OPTIONS_SIGNATURE, "program"));
        ASSERT_TRUE(wxTheApp != nullptr);
        ASSERT_TRUE(wxTheApp->IsGUI());
    }
};

TEST_F(Setup, LogIsWorking) {
    wxLogMessage("Setup file processed ");
}
