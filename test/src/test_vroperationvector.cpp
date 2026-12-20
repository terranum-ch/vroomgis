/***************************************************************************
 test_vroperationvector
 -------------------
 copyright            : (C) 2013 CREALP Lucien Schreiber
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
#include <wx/filename.h>

#include "test_param.h"
#include "vroperationvectorprofiler.h"
#include "vrlayervector.h"
#include "vrlayerraster.h"
#include "vrlayermanager.h"


class OperationVector : public ::testing::Test {
protected:
    vrLayerRasterGDAL *myRaster;
    vrLayerVectorOGR *myVector;

    void SetUp() override {
        OGRRegisterAll();
        GDALAllRegister();

        wxFileName myRasterName(g_TestPath, g_TestFileMNT);
        myRaster = new vrLayerRasterGDAL();
        myRaster->Open(myRasterName);

        wxFileName myVectorName(g_TestPath, g_TestProfile);
        myVector = new vrLayerVectorOGR();
        myVector->Open(myVectorName);
    }

    virtual void tearDown() {
        wxDELETE(myRaster);
        wxDELETE(myVector);
    }
};

TEST_F(OperationVector, CreateProfileObject) {
    EXPECT_TRUE(myRaster->IsOK());
    EXPECT_TRUE(myVector->IsOK());

    OGRFeature* myFeat = myVector->GetNextFeature(true);
    vrOperationVectorProfiler myProfiler(myFeat->GetGeometryRef(), myRaster);
    EXPECT_TRUE(myProfiler.IsOk());

    OGRFeature::DestroyFeature(myFeat);
}

TEST_F(OperationVector, DoProfile) {
    OGRFeature* myFeat = myVector->GetNextFeature(true);
    vrOperationVectorProfiler myProfiler(myFeat->GetGeometryRef(), myRaster);
    EXPECT_TRUE(myProfiler.DoProfile());
    EXPECT_TRUE(myProfiler.GetResultRef()->GetCount() > 0);
    OGRFeature::DestroyFeature(myFeat);
}

TEST_F(OperationVector, ProfileOut) {
    vrLayerManager myManager;
    wxFileName myOutPtName(g_TestPathOutput, g_TestProfileOutPt);
    myManager.Erase(myOutPtName);

    wxFileName myOutLineName(g_TestPathOutput, g_TestProfileOutLine);
    myManager.Erase(myOutLineName);

    vrLayerVectorOGR myOutPt;
    EXPECT_TRUE(myOutPt.Create(myOutPtName, wkbPoint));

    OGRFeature* myFeat = myVector->GetNextFeature(true);
    vrOperationVectorProfiler myProfiler(myFeat->GetGeometryRef(), myRaster);
    EXPECT_TRUE(myProfiler.DoProfile());
    int myNumResult = myProfiler.GetResultRef()->GetCount();

    for (unsigned int i = 0; i < myNumResult; i++) {
        OGRPoint myPt;
        EXPECT_TRUE(myProfiler.GetResultPoint(i, &myPt));
        EXPECT_TRUE(myOutPt.AddFeature(&myPt) != wxNOT_FOUND);
    }

    vrLayerVectorOGR myOutLine;
    EXPECT_TRUE(myOutLine.Create(myOutLineName, wkbLineString));
    OGRLineString myLine;
    EXPECT_TRUE(myProfiler.GetResultLine(&myLine));
    EXPECT_TRUE(myOutLine.AddFeature(&myLine) != wxNOT_FOUND);
}

TEST_F(OperationVector, ProfileGeometries) {
    OGRFeature* myFeat = myVector->GetNextFeature(true);
    vrOperationVectorProfiler myProfiler(myFeat->GetGeometryRef(), myRaster);
    EXPECT_TRUE(myProfiler.DoProfile());
    // int myNumResult = myProfiler.GetResultRef()->GetCount();

    OGRPoint myPt0;
    OGRPoint myPtEnd;
    OGRLineString* myLine = static_cast<OGRLineString*>(myFeat->GetGeometryRef());

    EXPECT_TRUE(myProfiler.GetResultPoint(0, &myPt0));
    EXPECT_TRUE(myPt0.getX() == myLine->getX(0));
    EXPECT_TRUE(myPt0.getY() == myLine->getY(0));

    EXPECT_TRUE(myProfiler.GetIncrementDistance() > 0);

    OGRFeature::DestroyFeature(myFeat);
}

TEST_F(OperationVector, ProfileInvalidInputs) {
    // used to dereference the null geometry / raster in the constructor
    vrOperationVectorProfiler myNoGeom(nullptr, myRaster);
    EXPECT_FALSE(myNoGeom.IsOk());
    EXPECT_FALSE(myNoGeom.DoProfile());

    OGRFeature* myFeat = myVector->GetNextFeature(true);
    vrOperationVectorProfiler myNoRaster(myFeat->GetGeometryRef(), nullptr);
    EXPECT_FALSE(myNoRaster.IsOk());

    // band index out of range
    vrOperationVectorProfiler myProfiler(myFeat->GetGeometryRef(), myRaster);
    EXPECT_FALSE(myProfiler.DoProfile(5));
    EXPECT_FALSE(myProfiler.DoProfile(-1));
    EXPECT_EQ(myProfiler.GetResultRef()->GetCount(), 0);
    OGRFeature::DestroyFeature(myFeat);
}

TEST_F(OperationVector, ProfileTwiceAndResultLine) {
    OGRFeature* myFeat = myVector->GetNextFeature(true);
    vrOperationVectorProfiler myProfiler(myFeat->GetGeometryRef(), myRaster);
    ASSERT_TRUE(myProfiler.DoProfile());
    size_t myCount = myProfiler.GetResultRef()->GetCount();
    ASSERT_GT(myCount, 0u);

    // results used to be appended at each call
    ASSERT_TRUE(myProfiler.DoProfile());
    EXPECT_EQ(myProfiler.GetResultRef()->GetCount(), myCount);

    OGRLineString myLine;
    EXPECT_TRUE(myProfiler.GetResultLine(&myLine));
    EXPECT_EQ((size_t)myLine.getNumPoints(), myCount);

    // a point isn't a line
    OGRPoint myPoint;
    EXPECT_FALSE(myProfiler.GetResultLine(&myPoint));
    OGRFeature::DestroyFeature(myFeat);
}
