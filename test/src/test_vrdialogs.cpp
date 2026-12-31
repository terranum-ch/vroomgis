// Tests for the dialogs of the raster tools: they are created but not displayed.

#include <gtest/gtest.h>

#include "dialogs/vrdemmerge_dlg.h"
#include "dialogs/vrhillshade_dlg.h"
#include "dialogs/vrreproject_dlg.h"
#include "gdal_priv.h"

class vrDialogsTest : public ::testing::Test {
  public:
    void SetUp() override {
        GDALAllRegister();
    }
};

TEST_F(vrDialogsTest, CreateDEMMerge) {
    vrDEMMergeDlg dialog(nullptr);
    EXPECT_EQ(dialog.GetOperations().GetCount(), 0u);
    EXPECT_FALSE(dialog.GetOutput().IsOk());
}

TEST_F(vrDialogsTest, CreateHillshade) {
    vrHillshadeDlg dialog(nullptr);
    EXPECT_FALSE(dialog.GetInput().IsOk());
    EXPECT_EQ(dialog.GetOptions().azimuth, 315);
}

TEST_F(vrDialogsTest, CreateReproject) {
    vrReprojectDlg dialog(nullptr);
    EXPECT_FALSE(dialog.GetInput().IsOk());
    EXPECT_TRUE(dialog.IsAddedToDisplay());
}
