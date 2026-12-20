#include <gtest/gtest.h>
#ifndef WX_PRECOMP
#include "wx/wx.h"
#endif

// A GUI application object: wxInitialize() alone only starts wxBase (a console app), so with wxGTK the
// toolkit is never initialised and creating a font, a pen, a DC or a window crashes.
class vrTestApp : public wxApp {
  public:
    bool OnInit() override {
        return true;  // no command line parsing: the arguments belong to GoogleTest
    }
};

// A failed wxASSERT shows a modal dialog with a GUI application: report it as a test failure instead, so that a
// headless run (CI) doesn't hang.
static void vrTestAssertHandler(const wxString& file, int line, const wxString& func, const wxString& cond,
                                const wxString& msg) {
    ADD_FAILURE_AT(file.utf8_str(), line) << "wxASSERT failed in " << func << "(): " << cond << " " << msg;
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);

    // gtest_discover_tests lists the tests at build time, where there may be no display
    if (GTEST_FLAG_GET(list_tests)) {
        return RUN_ALL_TESTS();
    }

    wxApp::SetInstance(new vrTestApp());
    if (!wxEntryStart(argc, argv)) {
        fprintf(stderr, "Unable to initialise the GUI toolkit (no display? use xvfb-run on Linux)\n");
        return 1;
    }
    wxTheApp->CallOnInit();
    wxSetAssertHandler(vrTestAssertHandler);
    wxLog::SetActiveTarget(new wxLogStderr());

    int result = RUN_ALL_TESTS();

    wxTheApp->OnExit();
    wxEntryCleanup();
    return result;
}
