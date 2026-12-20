#include <gtest/gtest.h>
#ifndef WX_PRECOMP
#include "wx/wx.h"
#endif

#ifdef __WXGTK__
#include <chrono>
#include <cstdlib>
#include <thread>

// from <gtk/gtk.h>, whose include path the test target doesn't have (gboolean is an int)
extern "C" int gtk_init_check(int* argc, char*** argv);
extern "C" void gtk_disable_setlocale(void);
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
// ctest starts one process per test, in parallel, and on a busy CI runner Xvfb sometimes refuses a connection: GTK
// then fails to initialise. Retry here: once GTK is initialised, the gtk_init_check() wxWidgets calls only reuses the
// open display.
static bool vrTestInitGtk(int* argc, char*** argv) {
    gtk_disable_setlocale();  // as wxWidgets does: the locale is left to wxLocale
    for (int i = 0; i < 20; i++) {
        if (gtk_init_check(argc, argv)) {
            if (i > 0) {
                fprintf(stderr, "GTK initialised after %d retries\n", i);
            }
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(250));
    }
    const char* myDisplayName = std::getenv("DISPLAY");
    fprintf(stderr, "Unable to initialise GTK on the display \"%s\"\n",
            myDisplayName ? myDisplayName : "(DISPLAY not set)");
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
    if (!vrTestInitGtk(&argc, &argv)) {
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
