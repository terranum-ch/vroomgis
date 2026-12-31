/***************************************************************************
 vrlayervectorc2p.cpp

 -------------------
 copyright            : (C) 2010 CREALP Lucien Schreiber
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

#include "vrlayervectorc2p.h"

#include "vrlabel.h"
#include "vrrendervectorc2p.h"

void vrLayerVectorC2P::_DrawPoint(wxDC* dc, OGRFeature* feature, OGRGeometry* geometry, const wxRect2DDouble& coord,
                                  const vrRender* render, vrLabel* label, double pxsize) {
    // dips can only be drawn with a dips render (a default vector render is used for unsupported layer types)
    if (render->GetType() != vrRENDER_VECTOR_C2P_DIPS) {
        return;
    }
    vrRenderVectorC2PDips* myRender = (vrRenderVectorC2PDips*)render;
    const int myDipWidth = myRender->GetDipWidth();
    wxPen myDefaultPen(myRender->GetDipColour(0), myRender->GetSize());
    wxPen mySelPen(myRender->GetSelectionColour(), myRender->GetSize());

    wxGraphicsContext* gdc = dc->GetGraphicsContext();
    if (gdc == nullptr) {
        wxLogError("C2P layers can only be drawn with a graphics context");
        return;
    }

    double myWidth = 0, myHeight = 0;
    gdc->GetSize(&myWidth, &myHeight);

    // get direction
    double myDir = feature->GetFieldAsDouble(1);
    OGRPoint* myGeom = (OGRPoint*)geometry;
    wxPoint myPt = _GetPointFromReal(wxPoint2DDouble(myGeom->getX(), myGeom->getY()), coord.GetLeftTop(), pxsize);

    // Create | line
    wxGraphicsPath myVPath = gdc->CreatePath();
    myVPath.MoveToPoint(0.0, 0.0);
    myVPath.AddLineToPoint(0.0, -1.0 * myDipWidth);
    // Create -- line
    wxGraphicsPath myHPath = gdc->CreatePath();
    myHPath.MoveToPoint(-1.5 * myDipWidth, 0.0);
    myHPath.AddLineToPoint(1.5 * myDipWidth, 0.0);

    // Rotate
    wxGraphicsMatrix myRotateMatrix = gdc->CreateMatrix();
    myRotateMatrix.Rotate((myDir * M_PI) / 180);
    myVPath.Transform(myRotateMatrix);
    myHPath.Transform(myRotateMatrix);

    // Translate to position
    wxGraphicsMatrix myTranslateMatrix = gdc->CreateMatrix();
    myTranslateMatrix.Translate(myPt.x, myPt.y);
    myVPath.Transform(myTranslateMatrix);
    myHPath.Transform(myTranslateMatrix);

    // ensure intersecting display. The box is computed from the segment ends: wxGraphicsPath::GetBox() gives an
    // empty box for a horizontal or vertical segment (macOS), the dips at 0, 90, 180 or 270 degrees weren't drawn.
    const wxPoint2DDouble myEnds[] = {wxPoint2DDouble(0.0, 0.0), wxPoint2DDouble(0.0, -1.0 * myDipWidth),
                                      wxPoint2DDouble(-1.5 * myDipWidth, 0.0), wxPoint2DDouble(1.5 * myDipWidth, 0.0)};
    double myMinX = 0, myMinY = 0, myMaxX = 0, myMaxY = 0;
    for (int i = 0; i < 4; i++) {
        wxDouble myX = myEnds[i].m_x;
        wxDouble myY = myEnds[i].m_y;
        myRotateMatrix.TransformPoint(&myX, &myY);
        myX += myPt.x;
        myY += myPt.y;
        if (i == 0) {
            myMinX = myMaxX = myX;
            myMinY = myMaxY = myY;
            continue;
        }
        myMinX = wxMin(myMinX, myX);
        myMaxX = wxMax(myMaxX, myX);
        myMinY = wxMin(myMinY, myY);
        myMaxY = wxMax(myMaxY, myY);
    }
    if (myMaxX < 0 || myMinX > myWidth || myMaxY < 0 || myMinY > myHeight) {
        return;
    }

    if (myMaxX - myMinX < 1 && myMaxY - myMinY < 1) {
        return;
    }

    // create family pen if needed
    if (!myRender->IsUsingDefaultColour()) {
        int myFamily = feature->GetFieldAsInteger(3);
        if (!myRender->IsFamilyVisible(myFamily)) {
            return;
        }

        myDefaultPen.SetColour(myRender->GetDipColour(myFamily));
        myDefaultPen.SetWidth(myRender->GetSize());
    }
    wxPen myActualPen = myDefaultPen;
    int bselected = 0;
    if (IsFeatureSelected(feature->GetFID())) {
        myActualPen = mySelPen;
        bselected = 1;
    }

    // draw outline if asked
    if (myRender->GetOutline()) {
        wxPen myOutlinePen(*wxBLACK, myRender->GetSize() + 2);
        myOutlinePen.SetColour(myRender->GetOutlineColour(myActualPen.GetColour()));
        gdc->SetPen(myOutlinePen);
        gdc->StrokePath(myHPath);
        gdc->StrokePath(myVPath);
    }

    gdc->SetPen(myActualPen);
    gdc->StrokePath(myHPath);
    gdc->StrokePath(myVPath);
    ++m_objectDrawn;
    ++m_drawnVertex;

    // label feature
    if (label != nullptr && label->IsActive()) {
        OGRPoint myImgPt;
        myImgPt.setX(myPt.x);
        myImgPt.setY(myPt.y);
        label->SetFeatureSelected(bselected == 1);
        label->AddFeature((long)feature->GetFID(), &myImgPt, wxString::Format("%1.f", feature->GetFieldAsDouble(0)), myDir);
        label->Draw(gdc, coord, render, pxsize);
    }
}

void vrLayerVectorC2P::_DrawPolygon(wxDC* dc, OGRFeature* feature, OGRGeometry* geometry, const wxRect2DDouble& coord,
                                    const vrRender* render, vrLabel* label, double pxsize) {
    // C2P polygons can only be drawn with a C2P polygon render (a default vector render is used for
    // unsupported layer types)
    if (render->GetType() != vrRENDER_VECTOR_C2P_POLY) {
        return;
    }
    OGRPolygon* myPolygon = (OGRPolygon*)geometry;
    int iNumRing = myPolygon->getNumInteriorRings() + 1;

    wxGraphicsContext* gdc = dc->GetGraphicsContext();
    if (gdc == nullptr) {
        wxLogError("C2P layers can only be drawn with a graphics context");
        return;
    }

    wxGraphicsPath myPath = gdc->CreatePath();
    for (int i = 0; i < iNumRing; i++) {
        wxGraphicsPath myPolyPath = gdc->CreatePath();
        OGRLineString* myRing = nullptr;
        if (i == 0) {
            myRing = myPolygon->getExteriorRing();
        } else {
            myRing = myPolygon->getInteriorRing(i - 1);
        }
        wxASSERT(myRing);
        int iNumVertex = myRing->getNumPoints();
        if (iNumVertex <= 1) {
            wxLogWarning(_("Polygon with FID: %lld has an incorrect ring (less than a vertex!). Total number of ring "
                           "for that polygon is: %d"),
                         (long long)feature->GetFID(), iNumRing);
            continue;
        }
        myPolyPath.MoveToPoint(
            _GetPointFromReal(wxPoint2DDouble(myRing->getX(0), myRing->getY(0)), coord.GetLeftTop(), pxsize));
        for (int v = 0; v < iNumVertex; v++) {
            myPolyPath.AddLineToPoint(
                _GetPointFromReal(wxPoint2DDouble(myRing->getX(v), myRing->getY(v)), coord.GetLeftTop(), pxsize));
        }
        myPolyPath.CloseSubpath();
        myPath.AddPath(myPolyPath);
    }

    // check intersection and minimum size
    double myWidth = 0, myHeight = 0;
    gdc->GetSize(&myWidth, &myHeight);
    wxRect2DDouble myWndRect(0, 0, myWidth, myHeight);
    wxRect2DDouble myPathRect = myPath.GetBox();
    if (!_Intersects(myPathRect, myWndRect)) {
        return;
    }

    if (myPathRect.GetSize().x < 1 && myPathRect.GetSize().y < 1) {
        return;
    }

    // Brush and Pen
    vrRenderVectorC2PPoly* myRender = (vrRenderVectorC2PPoly*)render;
    wxPen myPen(myRender->GetColorPen(), myRender->GetSize());
    wxPen mySelPen(myRender->GetSelectionColour(), myRender->GetSize());
    wxBrush myBrush(myRender->GetColorBrush(), myRender->GetBrushStyle());

    // family based brush
    gdc->SetBrush(myBrush);
    if (!myRender->IsUsingDefaultBrush()) {
        int myFamily = feature->GetFieldAsInteger(1);
        myBrush.SetStyle(wxBRUSHSTYLE_SOLID);
        myBrush.SetColour(myRender->GetPolyColour(myFamily));
        gdc->SetBrush(myBrush);
    }

    gdc->SetPen(myPen);
    if (IsFeatureSelected(feature->GetFID())) {
        gdc->SetPen(mySelPen);
    }
    gdc->DrawPath(myPath);
}

vrLayerVectorC2P::vrLayerVectorC2P() {
    wxASSERT(m_dataset == nullptr);
    wxASSERT(m_layer == nullptr);
    m_driverType = vrDRIVER_VECTOR_C2P;
    m_activeLayerIndex = CT_DIP;
}

vrLayerVectorC2P::~vrLayerVectorC2P() {}

bool vrLayerVectorC2P::Open(const wxFileName& filename, bool readwrite) {
    wxFileName myFileName = filename;
    // Support layer number to open in extension (.c2p 1) open layer 1
    m_activeLayerIndex = 0;
    wxRegEx reLayer(_T("(c2p) ([0-9]+)"), wxRE_ADVANCED);
    if (reLayer.Matches(myFileName.GetExt())) {
        wxASSERT(reLayer.GetMatchCount() == 2 + 1);
        wxString myLayerNumTxt = reLayer.GetMatch(myFileName.GetExt(), 2);
        m_activeLayerIndex = wxAtoi(myLayerNumTxt);
        myFileName.SetExt(_T("c2p"));
    }

    // Need to reimplement Open to allow opening c2p files as if it was sqlite.
    _Close();
    wxASSERT(m_dataset == nullptr);

    m_fileName = filename;
    GDALDriver* myDriver = GetGDALDriverManager()->GetDriverByName("SQLite");
    // OGRSFDriverRegistrar *myRegistar = OGRSFDriverRegistrar::GetRegistrar();
    // OGRSFDriver *myDriver = myRegistar->GetDriverByName("SQLite");
    if (myDriver == nullptr) {
        wxLogError(_("Unable to load SQLite Driver! GDAL is maybe not compiled with SQLite support"));
        return false;
    }

    m_dataset = (GDALDataset*)GDALOpenEx(myFileName.GetFullPath(), GDAL_OF_VECTOR | GDAL_OF_UPDATE, nullptr, nullptr, nullptr);
    if (m_dataset == nullptr) {
        wxLogError("Unable to open %s", myFileName.GetFullName());
        return false;
    }
    // m_dataset->SetDriver(myDriver);

    // get layer
    wxASSERT(m_layer == nullptr);
    wxLogMessage("Found %d layer", m_dataset->GetLayerCount());
    m_layer = m_dataset->GetLayer(m_activeLayerIndex);
    if (m_layer == nullptr) {
        wxLogError("Unable to get layer %d, number of layer found : %d", m_activeLayerIndex,
                   m_dataset->GetLayerCount());
        return false;
    }
    return true;
}

CT_LAYER_TYPE vrLayerVectorC2P::GetActiveLayerType() {
    return (CT_LAYER_TYPE)m_activeLayerIndex;
}

wxFileName vrLayerVectorC2P::GetDisplayName() {
    wxASSERT(m_layer);
    wxString myLayerName(m_layer->GetName());
    wxFileName myDisplayName(wxEmptyString, wxEmptyString, _T("UNKNOWN"), wxEmptyString);
    if (myLayerName == _T("CT_DIP")) {
        myDisplayName.Assign(wxEmptyString, wxEmptyString, _T("DIPS"), wxEmptyString);
    }
    if (myLayerName == _T("CT_POLYGON")) {
        myDisplayName.Assign(wxEmptyString, wxEmptyString, "POLYGONS", wxEmptyString);
    }
    return myDisplayName;
}

long vrLayerVectorC2P::AddFeature(OGRGeometry* geometry, void* data) {
    wxASSERT(m_layer);
    OGRFeature* myFeature = OGRFeature::CreateFeature(m_layer->GetLayerDefn());
    wxASSERT(m_layer);
    myFeature->SetGeometry(geometry);

    if (data != nullptr) {
        if (m_activeLayerIndex == CT_DIP) {
            wxArrayDouble* myArray = (wxArrayDouble*)data;
            wxASSERT(myArray->GetCount() == 4);
            myFeature->SetField(0, myArray->Item(1));
            myFeature->SetField(1, myArray->Item(2));
            myFeature->SetField(2, myArray->Item(0));
            myFeature->SetField(3, myArray->Item(3));
        } else if (m_activeLayerIndex == CT_POLYGON) {
            wxArrayString* myArray = (wxArrayString*)data;
            wxASSERT(myArray->GetCount() == 2);
            myFeature->SetField(0, (const char*)myArray->Item(0).mb_str(wxConvUTF8));
            myFeature->SetField(1, wxAtoi(myArray->Item(1)));
        }
    }

    if (m_layer->CreateFeature(myFeature) != OGRERR_NONE) {
        wxLogError(_("Error creating feature"));
        OGRFeature::DestroyFeature(myFeature);
        return wxNOT_FOUND;
    }
    long myFeatureID = myFeature->GetFID();
    wxASSERT(myFeatureID != OGRNullFID);
    OGRFeature::DestroyFeature(myFeature);
    return myFeatureID;
}

bool vrLayerVectorC2P::DeleteFeature(long fid) {
    return m_layer->DeleteFeature(fid) == OGRERR_NONE;
}

bool vrLayerVectorC2P::GetDataExtent(OGREnvelope& extent) {
    wxASSERT(m_layer);
    if (wkbFlatten(m_layer->GetGeomType()) != wkbPoint) {
        return vrLayerVectorOGR::GetDataExtent(extent);
    }

    // dips without position are stored at (NoData, NoData): they must not be part of the extent
    extent = OGREnvelope();
    ClearSpatialFilter();
    m_layer->ResetReading();
    OGRFeature* myFeat = nullptr;
    while ((myFeat = m_layer->GetNextFeature()) != nullptr) {
        OGRPoint* myPt = dynamic_cast<OGRPoint*>(myFeat->GetGeometryRef());
        if (myPt != nullptr && !myPt->IsEmpty() &&
            !(wxIsSameDouble(myPt->getX(), GetNoDataValue()) && wxIsSameDouble(myPt->getY(), GetNoDataValue()))) {
            extent.Merge(myPt->getX(), myPt->getY());
        }
        OGRFeature::DestroyFeature(myFeat);
    }
    m_layer->ResetReading();
    return extent.IsInit();
}

bool vrLayerVectorC2P::GetExtent(vrRealRect& rect) {
    if (m_layer == nullptr) {
        wxLogError("Layer isn't inited");
        return false;
    }

    wxASSERT(m_layer);
    m_layer->SetSpatialFilter(nullptr);
    rect = vrRealRect();
    if (m_layer->GetFeatureCount() == 0) {
        rect.SetLeftBottom(wxPoint2DDouble(0.0, 0.0));
        rect.SetRightTop(wxPoint2DDouble(1000.0, 1000.0));
        return true;
    }

    OGREnvelope myExtent;
    if (wkbFlatten(m_layer->GetGeomType()) == wkbPoint) {
        if (!GetDataExtent(myExtent)) {
            // only NoData points: same default extent as an empty layer
            myExtent.Merge(0.0, 0.0);
            myExtent.Merge(1000.0, 1000.0);
        }
    } else {
        OGRErr extent_err = m_layer->GetExtent(&myExtent);
        if (extent_err != OGRERR_NONE) {
            wxLogError("Error getting extent (%d)!", extent_err);
            return false;
        }
    }

    rect.SetLeftBottom(wxPoint2DDouble(myExtent.MinX, myExtent.MinY));
    rect.SetRightTop(wxPoint2DDouble(myExtent.MaxX, myExtent.MaxY));
    return true;
}

double vrLayerVectorC2P::GetNoDataValue() {
    return -9999;
}
