#include <gtest/gtest.h>
#ifndef WX_PRECOMP
#include "wx/wx.h"
#endif

#ifdef __WXGTK__
#include <X11/Xlib.h>

#include <chrono>
#include <cstdlib>
#include <thread>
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

#ifdef __WXGTK__
// ctest starts one process per test, in parallel: on a busy CI runner Xvfb sometimes refuses a connection. Wait for
// the display to accept us before initialising GTK, which would otherwise fail at once.
static bool vrTestWaitForDisplay() {
    const char* myDisplayName = std::getenv("DISPLAY");
    for (int i = 0; i < 10; i++) {
        Display* myDisplay = XOpenDisplay(nullptr);
        if (myDisplay != nullptr) {
            XCloseDisplay(myDisplay);
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }
    fprintf(stderr, "Unable to open the X display \"%s\"\n", myDisplayName ? myDisplayName : "(DISPLAY not set)");
    return false;
}
#endif

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);

    // gtest_discover_tests lists the tests at build time, where there may be no display
    if (GTEST_FLAG_GET(list_tests)) {
        return RUN_ALL_TESTS();
    }

#ifdef __WXGTK__
    if (!vrTestWaitForDisplay()) {
        return 1;
    }
#endif

    // set before wxEntryStart: an initialisation error would otherwise be logged into a GUI log nobody shows
    wxLog::SetActiveTarget(new wxLogStderr());
    wxApp::SetInstance(new vrTestApp());
    if (!wxEntryStart(argc, argv)) {
        fprintf(stderr, "Unable to initialise the GUI toolkit (no display? use xvfb-run on Linux)\n");
        return 1;
    }
    wxTheApp->CallOnInit();
    wxSetAssertHandler(vrTestAssertHandler);
    // again: the GUI application installs its own log target, which shows every message in a dialog
    delete wxLog::SetActiveTarget(new wxLogStderr());

    int result = RUN_ALL_TESTS();

    wxTheApp->OnExit();
    wxEntryCleanup();
    return result;
}
