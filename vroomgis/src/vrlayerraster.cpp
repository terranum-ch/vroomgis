/***************************************************************************
 vrlayerraster.cpp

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

#include "vrlayerraster.h"

#include <wx/rawbmp.h>

#include <cmath>

#include "vrrender.h"  // for symbology;

vrLayerRaster::vrLayerRaster() {
    m_dataset = nullptr;
}

vrLayerRaster::~vrLayerRaster() {}

bool vrLayerRaster::IsOK() {
    if (m_dataset == nullptr) {
        wxLogError("Dataset not inited");
        return false;
    }
    return true;
}

OGRSpatialReference vrLayerRaster::GetSpatialRef() {
    const OGRSpatialReference* mySRS = m_dataset != nullptr ? m_dataset->GetSpatialRef() : nullptr;
    return mySRS != nullptr ? *mySRS : OGRSpatialReference();
}

// this function is mostly for vector layers.
// raster have almost allways data
bool vrLayerRaster::HasData() {
    return IsOK();
}

bool vrLayerRasterGDAL::_Close() {
    m_oneBandMin = 0;
    m_oneBandMax = 0;
    m_oneBandNoData = 0;
    m_oneBandHasNoData = false;
    m_oneBandHasStat = false;
    // extent cache of the previous file
    m_imgExtent = vrRealRect();
    m_imgPxSize = wxDefaultSize;

    if (m_dataset == nullptr) {
        return false;
    }

    // wxLogMessage("Closing raster data NOW");
    GDALClose(m_dataset);
    m_dataset = nullptr;
    return true;
}

wxSize vrLayerRaster::GetPixelSize() {
    wxSize mySize = wxDefaultSize;
    if (m_dataset != nullptr) {
        mySize.SetWidth(m_dataset->GetRasterXSize());
        mySize.SetHeight(m_dataset->GetRasterYSize());
    }
    return mySize;
}

bool vrLayerRaster::GetGeoTransform(wxArrayDouble& geotransform) {
    geotransform.Clear();
    if (m_dataset == nullptr) {
        return false;
    }

    double myTransform[] = {0, 0, 0, 0, 0, 0};
    if (m_dataset->GetGeoTransform(&myTransform[0]) != CE_None) {
        wxLogError(_("Error getting geotransform data!"));
        return false;
    }

    for (int i = 0; i < 6; i++) {
        geotransform.Add(myTransform[i]);
    }
    return true;
}

// 0 if the geotransform isn't available
double vrLayerRaster::GetPixelWidth() {
    wxArrayDouble myGeotransform;
    if (!GetGeoTransform(myGeotransform)) {
        return 0;
    }
    return myGeotransform[1];
}

// 0 if the geotransform isn't available
double vrLayerRaster::GetPixelHeight() {
    wxArrayDouble myGeotransform;
    if (!GetGeoTransform(myGeotransform)) {
        return 0;
    }
    return myGeotransform[5];
}

/***************************************************************************/ /**
 @brief Compute all position info for displaying a raster
 @param pximgsize Size of image in pixels stored on disk
 @param imgextent Coordinate Extent of the raster
 @param wndextent Coordinate extent of the Window
 @param pxsize Pixel conversion Reality - Window
 @param pximginfo Part of the raster to read in pixels
 @param pximgpos Position and size of the raster for displaying it on the window
 @return  true if computing was successfull
 @author Lucien Schreiber (c) CREALP 2010
 @date 17 mars 2010
  *******************************************************************************/
bool vrLayerRasterGDAL::_ComputeDisplayPosSize(const wxSize& pximgsize, const vrRealRect& imgextent,
                                               const vrRealRect& wndextent, double pxsize, wxRect& pximginfo,
                                               wxRect& pximgpos) {
    // get intersection between display and img
    vrRealRect myWndExtentTemp = wndextent;
    wxASSERT(myWndExtentTemp == wndextent);

    pximginfo = wxRect(0, 0, 0, 0);
    pximgpos = wxRect(0, 0, 0, 0);

    vrRealRect myIntersect = myWndExtentTemp.Intersect(imgextent);
    if (!myIntersect.IsOk()) {
        wxLogMessage("Image out of the dislay, intersection is null");
        return false;
    }

    // width of image to display (in pixels)
    int pxWidthVisible = wxRound(myIntersect.m_width * pximgsize.GetWidth() / imgextent.m_width);
    int pxHeightVisible = wxRound(myIntersect.m_height * pximgsize.GetHeight() / imgextent.m_height);

    // starting position from where we get image data (px)
    int ximg = wxRound((myIntersect.GetLeft() - imgextent.GetLeft()) * pximgsize.GetWidth() / imgextent.m_width);
    int yimg = wxRound((myIntersect.GetTop() - imgextent.GetTop()) * pximgsize.GetHeight() / imgextent.m_height);

    // position for displaying the bitmap (in pixels)
    int vx = wxRound((myIntersect.GetLeft() - wndextent.GetLeft()) / pxsize);
    int vy = wxRound((wndextent.GetTop() - myIntersect.GetTop()) / pxsize);

    // pixels size of displayed bitmap
    int vw = wxRound(fabs(myIntersect.m_width / pxsize));
    int vh = wxRound(fabs(myIntersect.m_height / pxsize));

    // returning values
    pximginfo.SetTopLeft(wxPoint(ximg, yimg));
    pximginfo.width = pxWidthVisible;
    pximginfo.height = pxHeightVisible;

    pximgpos.x = vx;
    pximgpos.y = vy;
    pximgpos.SetWidth(vw);
    pximgpos.SetHeight(vh);

    if (pximginfo.IsEmpty()) {
        wxLogMessage("Image is outside the display.");
        return false;
    }

    return true;
}

bool vrLayerRasterGDAL::_GetRasterData(unsigned char** imgdata, const wxSize& outimgpxsize, const wxRect& readimgpxinfo,
                                       const vrRender* render) {
    wxASSERT(m_dataset);
    m_dataset->FlushCache();
    int myRasterCount = m_dataset->GetRasterCount();

    // check image size bigger than 0
    if (outimgpxsize.GetWidth() <= 0 || outimgpxsize.GetHeight() <= 0) {
        wxLogError("Dimentions of the image are invalid (%d, %d)", outimgpxsize.GetWidth(), outimgpxsize.GetHeight());
        return false;
    }

    if (myRasterCount < 1) {
        wxLogError("Raster %s has no band", m_fileName.GetFullName());
        return false;
    }

    // create array for image data (RGBRGBRGB...). Initialized, so that no part of the image is left undefined.
    unsigned int myimgLen = outimgpxsize.GetWidth() * outimgpxsize.GetHeight() * 3;
    *imgdata = (unsigned char*)calloc(myimgLen, 1);
    if (*imgdata == nullptr) {
        wxLogError("Image creation failed, out of memory");
        return false;
    }

    //
    // one band is either a palette based image, or greyscale. With two bands (e.g. grey + alpha), only the first
    // band is displayed, as for one band.
    //
    if (myRasterCount <= 2) {
        double myRange = 0;
        GDALDataType myDataType;
        int myScanSize = 0;
        void* myScanData = nullptr;
        GDALColorTable* pal = nullptr;
        GDALPaletteInterp pal_interp;
        GDALRasterBand* band = m_dataset->GetRasterBand(1);

        switch (band->GetColorInterpretation()) {
            case GCI_PaletteIndex:

                pal = band->GetColorTable();
                if (pal == nullptr) {
                    wxLogError("Couldn't find a palette for palette-based image");
                    if (*imgdata != nullptr) {
                        free(*imgdata);
                        *imgdata = nullptr;
                    }
                    return false;
                }

                pal_interp = pal->GetPaletteInterpretation();

                //
                // copy over all the palette indices and then
                // loop through the buffer replacing the values
                // with the correct RGB triples.
                //
                if (band->RasterIO(GF_Read, readimgpxinfo.GetX(), readimgpxinfo.GetY(), readimgpxinfo.GetWidth(),
                                   readimgpxinfo.GetHeight(), *imgdata, outimgpxsize.GetWidth(),
                                   outimgpxsize.GetHeight(), GDT_UInt16, 3, 0) != CE_None) {
                    wxLogError("Unknown error occured while reading palette based raster %s", m_fileName.GetFullName());
                    if (*imgdata != nullptr) {
                        free(*imgdata);
                        *imgdata = nullptr;
                    }
                    return false;
                }

                for (unsigned char* data = *imgdata; data != (*imgdata + myimgLen); data += 3) {
                    unsigned short int val = *((unsigned short int*)data);
                    const GDALColorEntry* color = pal->GetColorEntry(val);
                    if (color == nullptr) {
                        // index outside the colour table (e.g. NoData): white, as NoData for greyscale images
                        *(data + 0) = 255;
                        *(data + 1) = 255;
                        *(data + 2) = 255;
                    } else if (pal_interp == GPI_Gray) {
                        *(data + 0) = color->c1;
                        *(data + 1) = color->c1;
                        *(data + 2) = color->c1;
                    } else {
                        *(data + 0) = color->c1;
                        *(data + 1) = color->c2;
                        *(data + 2) = color->c3;
                    }
                }

                break;

            case GCI_Undefined:  // can we try to make a greyscale image?
            case GCI_GrayIndex:

                // computing statistics if not existing
                if (!_HasStat()) {
                    if (!_ComputeStat()) {
                        if (*imgdata != nullptr) {
                            free(*imgdata);
                            *imgdata = nullptr;
                        }
                        return false;
                    }
                }

                myRange = m_oneBandMax - m_oneBandMin;
                if (myRange <= 0) {
                    myRange = 1;
                }
                // wxASSERT(myRange > 0);
                myDataType = band->GetRasterDataType();

                // getting monoband image
                myScanSize = GDALGetDataTypeSizeBytes(myDataType);
                myScanData = CPLMalloc(myScanSize * outimgpxsize.GetWidth() * outimgpxsize.GetHeight());
                wxASSERT(myScanData);
                if (band->RasterIO(GF_Read, readimgpxinfo.GetX(), readimgpxinfo.GetY(), readimgpxinfo.GetWidth(),
                                   readimgpxinfo.GetHeight(), myScanData, outimgpxsize.GetWidth(),
                                   outimgpxsize.GetHeight(), myDataType, 0, 0) != CE_None) {
                    // if reading doesn't work, clean and exit.
                    wxLogError("Error gettign monoband raster, maybe out of memory");
                    if (myScanData != nullptr) {
                        CPLFree(myScanData);
                        myScanData = nullptr;
                    }
                    if (*imgdata != nullptr) {
                        free(*imgdata);
                        *imgdata = nullptr;
                    }
                    return false;
                }

                // transform monoband in RGB
                for (unsigned int i = 0; i < myimgLen; i += 3) {
                    double myGrayValDouble = _ReadGDALValueToDouble(myScanData, myDataType, i / 3);
                    // set nodata values to white!
                    // TODO: take nodata into account
                    int myGrayValInt = 255;
                    if (!m_oneBandHasNoData || !wxIsSameDouble(myGrayValDouble, m_oneBandNoData)) {
                        myGrayValInt = static_cast<int>((myGrayValDouble - m_oneBandMin) * (255 / myRange));
                    }

                    if (myGrayValInt < 0) myGrayValInt = 0;
                    if (myGrayValInt > 255) myGrayValInt = 255;

                    *(*imgdata + i) = myGrayValInt;
                    *(*imgdata + i + 1) = myGrayValInt;
                    *(*imgdata + i + 2) = myGrayValInt;
                }
                wxASSERT(myScanData != nullptr);
                CPLFree(myScanData);
                myScanData = nullptr;
                break;

            default:  // unsupported case

                wxLogError("Unsupported color interpretation %s",
                           GDALGetColorInterpretationName(band->GetColorInterpretation()));
                if (*imgdata != nullptr) {
                    free(*imgdata);
                    *imgdata = nullptr;
                }
                return false;
                break;
        }
    }

    //
    // if there are three or more banm_dataSet assume that the first three
    // are for RGB, unless told otherwise
    //
    if (myRasterCount >= 3) {
        for (int i = 1; i <= 3; i++) {
            int offs = 0;
            GDALRasterBand* band = m_dataset->GetRasterBand(i);

            switch (band->GetColorInterpretation()) {
                case GCI_RedBand:
                    offs = 0;
                    break;
                case GCI_GreenBand:
                    offs = 1;
                    break;
                case GCI_BlueBand:
                    offs = 2;
                    break;
                default:
                    // undefined or other interpretation (gray, alpha...): use the band position, otherwise this
                    // channel would never be filled
                    offs = i - 1;
                    break;
            }

            //
            // copy the image into the buffer using the proper offset
            // so we first copy over all Red values, then all Green
            // values, and then all Blue values
            //

            if (0 <= offs && offs < 3) {
                if (band->RasterIO(GF_Read, readimgpxinfo.GetX(), readimgpxinfo.GetY(), readimgpxinfo.GetWidth(),
                                   readimgpxinfo.GetHeight(), *imgdata + offs, outimgpxsize.GetWidth(),
                                   outimgpxsize.GetHeight(), GDT_Byte, 3, 0) != CE_None) {
                    wxLogError(_("Unknown error while reading band %i from %s"), i, m_fileName.GetFullName());
                    if (*imgdata != nullptr) {
                        free(*imgdata);
                        *imgdata = nullptr;
                    }
                    return false;
                }
            }
        }
    }

    return true;
}

bool vrLayerRasterGDAL::_GetRasterNoData(unsigned char** imgdata, const wxSize& outimgpxsize,
                                         const wxRect& readimgpxinfo, const vrRender* render) {
    wxASSERT(m_dataset);
    m_dataset->FlushCache();
    // int myRasterCount  = m_dataset->GetRasterCount();

    // check image size bigger than 0
    if (outimgpxsize.GetWidth() <= 0 || outimgpxsize.GetHeight() <= 0) {
        wxLogError("Dimentions of the image are invalid (%d, %d)", outimgpxsize.GetWidth(), outimgpxsize.GetHeight());
        return false;
    }

    // computing statistics if not existing
    if (!_HasStat()) {
        if (!_ComputeStat()) {
            return false;
        }
    }

    /*double myRange = 0;


    void * myScanData = nullptr;
    GDALColorTable *pal = nullptr;
    GDALPaletteInterp pal_interp;*/

    GDALRasterBand* band = m_dataset->GetRasterBand(1)->GetMaskBand();
    wxASSERT(band);
    int myMaskFlag = m_dataset->GetRasterBand(1)->GetMaskFlags();
    if (myMaskFlag == GMF_ALL_VALID) {
        wxLogMessage("this raster hasn't nodata values");
        return false;
    }

    // create array for image data (RGBRGBRGB...)
    /*unsigned int myimgLen = outimgpxsize.GetWidth() * outimgpxsize.GetHeight();
    *imgdata = (unsigned char *) malloc(myimgLen);
    if (*imgdata == nullptr) {
        wxLogError("Image creation failed, out of memory");
        return false;
    }*/

    GDALDataType myDataType;
    int myScanSize = 0;
    myDataType = band->GetRasterDataType();
    myScanSize = GDALGetDataTypeSizeBytes(myDataType);
    *imgdata = (unsigned char*)malloc(myScanSize * outimgpxsize.GetWidth() * outimgpxsize.GetHeight());
    if (*imgdata == nullptr) {
        wxLogError("Alpha Image creation failed, out of memory");
        return false;
    }

    /*for (int i = 0; i< myScanSize * outimgpxsize.GetWidth() * outimgpxsize.GetHeight(); i++) {
        *(*imgdata + i) = 0;
        if (i >= (myScanSize * outimgpxsize.GetWidth() * outimgpxsize.GetHeight()) / 2) {
            *(*imgdata + i) = 255;
        }

    }
    return true;*/

    if (band->RasterIO(GF_Read, readimgpxinfo.GetX(), readimgpxinfo.GetY(), readimgpxinfo.GetWidth(),
                       readimgpxinfo.GetHeight(), *imgdata, outimgpxsize.GetWidth(), outimgpxsize.GetHeight(),
                       myDataType, 0, 0) != CE_None) {
        // if reading doesn't work, clean and exit.
        wxLogError("Error gettign Alpha raster, maybe out of memory");
        if (*imgdata != nullptr) {
            free(*imgdata);
            *imgdata = nullptr;
        }
        return false;
    }
    return true;
}

double vrLayerRasterGDAL::_ReadGDALValueToDouble(void*& data, const GDALDataType& type, int index) {
    switch (type) {
        case GDT_Byte:
            return (double)((GByte*)data)[index];
            break;
        case GDT_UInt16:
            return (double)((GUInt16*)data)[index];
            break;
        case GDT_Int16:
            return (double)((GInt16*)data)[index];
            break;
        case GDT_UInt32:
            return (double)((GUInt32*)data)[index];
            break;
        case GDT_Int32:
            return (double)((GInt32*)data)[index];
            break;
        case GDT_Float32:
            return (double)((float*)data)[index];
            break;
        case GDT_Float64:
            return (double)((double*)data)[index];
            break;
        default:
            wxLogError("GDAL data type is not supported");
    }
    return 0.0;
}

bool vrLayerRasterGDAL::_ComputeStat() {
    int bResultMin = 0;
    int bResultMax = 0;
    int bResultNoData = 0;
    // bool bReturn = true;

    m_oneBandMin = 0;
    m_oneBandMax = 0;
    m_oneBandNoData = 0;
    m_oneBandHasNoData = false;
    m_oneBandHasStat = false;

    GDALRasterBand* myRasterBand = m_dataset->GetRasterBand(1);
    m_oneBandMin = myRasterBand->GetMinimum(&bResultMin);
    m_oneBandMax = myRasterBand->GetMaximum(&bResultMax);
    m_oneBandNoData = myRasterBand->GetNoDataValue(&bResultNoData);
    m_oneBandHasNoData = bResultNoData != 0;
    if (!m_oneBandHasNoData) {
        m_oneBandNoData = 0;
    }

    if (bResultMin == 1 && bResultMax == 1) {
        m_oneBandHasStat = true;
        return true;
    }

    // try computing statistics (take more time...)
    if (myRasterBand->ComputeStatistics(true, &m_oneBandMin, &m_oneBandMax, nullptr, nullptr, nullptr, nullptr) != CE_None) {
        wxLogWarning(_("Getting information for raster '%s' failed!\nThis image is either empty or corrupted."),
                     m_fileName.GetFullName());
        return false;
    }
    m_oneBandHasStat = true;
    return true;
}

bool vrLayerRasterGDAL::_HasStat() {
    // don't test min / max against 0: 0 is a valid value (e.g. 0 - 255 images)
    return m_oneBandHasStat;
}

bool vrLayerRasterGDAL::_HasExtent() {
    if (m_dataset == nullptr) {
        wxLogError("No layer opened");
        return false;
    }

    if (!m_imgExtent.IsOk()) {
        return false;
    }

    if (m_imgPxSize == wxDefaultSize) {
        wxLogError("Image size (pixels) isn't defined correctly");
        return false;
    }

    return true;
}

bool vrLayerRasterGDAL::_ComputeExtent() {
    if (m_dataset == nullptr) {
        wxLogError("No layer opened");
        return false;
    }

    wxASSERT(m_dataset);
    double adfGeoTransform[6];
    if (m_dataset->GetGeoTransform(adfGeoTransform) != CE_None) {
        wxLogWarning("Error getting geometric informations for layer : %s", m_fileName.GetFullName());
        // return false;
    }

    if (adfGeoTransform[5] > 0) {
        wxLogMessage("vertical pixel size is Wrong (should be negative) : %.2f", adfGeoTransform[5]);
        adfGeoTransform[5] = -1.0 * adfGeoTransform[5];
    }

    // top left corner
    wxPoint2DDouble mytopleft;
    mytopleft.m_x = adfGeoTransform[0] + adfGeoTransform[1] * 0.0 + adfGeoTransform[2] * 0.0;
    mytopleft.m_y = adfGeoTransform[3] + adfGeoTransform[4] * 0.0 + adfGeoTransform[5] * 0.0;

    // bottom left corner
    wxPoint2DDouble mybottomleft;
    mybottomleft.m_x = adfGeoTransform[0] + adfGeoTransform[1] * 0.0 + adfGeoTransform[2] * m_dataset->GetRasterYSize();
    mybottomleft.m_y = adfGeoTransform[3] + adfGeoTransform[4] * 0.0 + adfGeoTransform[5] * m_dataset->GetRasterYSize();

    // top right corner
    wxPoint2DDouble mytopright;
    mytopright.m_x = adfGeoTransform[0] + adfGeoTransform[1] * m_dataset->GetRasterXSize() + adfGeoTransform[2] * 0.0;
    mytopright.m_y = adfGeoTransform[3] + adfGeoTransform[4] * m_dataset->GetRasterXSize() + adfGeoTransform[5] * 0.0;

    // bottom right corner
    wxPoint2DDouble mybottomright;
    mybottomright.m_x = adfGeoTransform[0] + adfGeoTransform[1] * m_dataset->GetRasterXSize() +
                        adfGeoTransform[2] * m_dataset->GetRasterYSize();
    mybottomright.m_y = adfGeoTransform[3] + adfGeoTransform[4] * m_dataset->GetRasterXSize() +
                        adfGeoTransform[5] * m_dataset->GetRasterYSize();

    // compute extent
    // left
    double myleft = mytopleft.m_x;
    if (mybottomleft.m_x < mytopleft.m_x) {
        myleft = mybottomleft.m_x;
    }
    m_imgExtent.SetLeft(myleft);

    // right
    double myright = mytopright.m_x;
    if (mybottomright.m_x > mytopright.m_x) {
        myright = mybottomright.m_x;
    }
    m_imgExtent.SetRight(myright);

    // top
    double mytop = mytopleft.m_y;
    if (mytopright.m_y > mytopleft.m_y) {
        mytop = mytopright.m_y;
    }
    m_imgExtent.SetTop(mytop);

    // bottom
    double mybottom = mybottomleft.m_y;
    if (mybottomright.m_y < mybottomleft.m_y) {
        mybottom = mybottomright.m_y;
    }
    m_imgExtent.SetBottom(mybottom);

    m_imgPxSize = wxSize(m_dataset->GetRasterXSize(), m_dataset->GetRasterYSize());

    if (adfGeoTransform[2] != 0 || adfGeoTransform[4] != 0) {
        wxLogWarning("Layer %s contain following rotation informations (%.4f, %.4f). It may not be displayed correctly",
                     m_fileName.GetFullName(), adfGeoTransform[2], adfGeoTransform[4]);
    }

    return true;
}

vrLayerRasterGDAL::vrLayerRasterGDAL() {
    m_oneBandMin = 0;
    m_oneBandMax = 0;
    m_oneBandNoData = 0;
    m_oneBandHasNoData = false;
    m_oneBandHasStat = false;
}

vrLayerRasterGDAL::~vrLayerRasterGDAL() {
    _Close();
}

bool vrLayerRasterGDAL::Create(const wxFileName& filename) {
    return false;
}

bool vrLayerRasterGDAL::Open(const wxFileName& filename, bool readwrite) {
    // try to close
    _Close();
    wxASSERT(m_dataset == nullptr);

    // init filename and type
    m_fileName = filename;
    vrDrivers myDriver;
    m_driverType = myDriver.GetType(filename.GetExt());

    GDALAccess myAcces = GA_ReadOnly;
    if (readwrite) myAcces = GA_Update;

    m_dataset = (GDALDataset*)GDALOpen(filename.GetFullPath(), myAcces);
    if (m_dataset == nullptr) {
        wxLogError("Unable to open %s, maybe driver not registered -  GDALAllRegister()\nGDAL Error: '%s'",
                   filename.GetFullName(), wxString(CPLGetLastErrorMsg()));

        return false;
    }

    // load aux.xml informations
    m_dataset->SetDescription(filename.GetFullPath());
    return true;
}

bool vrLayerRasterGDAL::GetExtent(vrRealRect& rect) {
    // if extent exist : return it. otherwise, compute it
    if (_HasExtent()) {
        rect = m_imgExtent;
        return true;
    }

    if (_ComputeExtent()) {
        rect = m_imgExtent;
        return true;
    }

    wxLogError("Unable to compute the layer %s extent", m_fileName.GetFullName());
    return false;
}

bool vrLayerRasterGDAL::GetDataThread(wxImage* bmp, const vrRealRect& coord, double pxsize, const vrRender* render,
                                      vrLabel* label) {
    // get extent of raster
    vrRealRect myImgExtent;
    if (!GetExtent(myImgExtent)) {
        return false;
    }

    // compute visible part, position for raster
    wxRect myImgInfo;
    wxRect myImgPos;

    if (!_ComputeDisplayPosSize(m_imgPxSize, myImgExtent, coord, pxsize, myImgInfo, myImgPos)) {
        wxLogMessage("Raster %s invalid. Maybe outside the display", m_fileName.GetFullName());
        return false;
    }

    // raster inside display
    unsigned char* myimgdata = nullptr;
    if (!_GetRasterData(&myimgdata, wxSize(myImgPos.GetWidth(), myImgPos.GetHeight()), myImgInfo, render)) {
        wxASSERT(myimgdata == nullptr);
        return false;
    }

    wxImage myImg(myImgPos.GetWidth(), myImgPos.GetHeight());
    myImg.SetData(myimgdata, false);
    if (!myImg.IsOk()) {
        wxLogError("Creating raster failed");
        return false;
    }

    unsigned char* mynodata = nullptr;
    if (_GetRasterNoData(&mynodata, wxSize(myImgPos.GetWidth(), myImgPos.GetHeight()), myImgInfo, render)) {
        wxASSERT(mynodata != nullptr);
        myImg.SetAlpha(mynodata, false);
    }

    // user transparency
    int myUserTransparency = 255 - (render->GetTransparency() * 255 / 100);
    if (myUserTransparency != 255) {
        // without NoData mask, the image has no alpha channel yet: create it (as in GetData()), otherwise
        // row.Alpha() dereferences a null alpha buffer
        bool bTransparancyAdded = false;
        if (!myImg.HasAlpha()) {
            myImg.SetAlpha();
            bTransparancyAdded = true;
        }
        wxImagePixelData data(myImg);
        wxImagePixelData::Iterator row(data);
        for (int y = 0; y < myImgPos.GetHeight(); y++) {
            wxImagePixelData::Iterator col = row;
            for (int x = 0; x < myImgPos.GetWidth(); x++, ++row) {
                if (bTransparancyAdded || row.Alpha() != 0) {
                    row.Alpha() = myUserTransparency;
                }
            }
            row = col;
            row.OffsetY(data, 1);
        }
    }

    // build the layer image: same size as the display, fully transparent except where the raster is. Built
    // directly as a wxImage (no wxBitmap), so the alpha channel is the same on all platforms. The layers images
    // are merged afterwards: without alpha, each one would hide the layers below.
    wxSize myOutSize = bmp->GetSize();
    if (myOutSize.GetWidth() <= 0 || myOutSize.GetHeight() <= 0) {
        wxLogError("Destination image size is invalid (%d, %d)", myOutSize.GetWidth(), myOutSize.GetHeight());
        return false;
    }
    wxImage myOut(myOutSize, true);  // black
    myOut.InitAlpha();
    memset(myOut.GetAlpha(), 0, myOutSize.GetWidth() * myOutSize.GetHeight());

    // copy the raster, clipped to the destination image
    const unsigned char* myRGB = myImg.GetData();
    const unsigned char* myAlpha = myImg.HasAlpha() ? myImg.GetAlpha() : nullptr;
    unsigned char* myOutRGB = myOut.GetData();
    unsigned char* myOutAlpha = myOut.GetAlpha();
    for (int y = 0; y < myImgPos.GetHeight(); y++) {
        int myOutY = myImgPos.GetY() + y;
        if (myOutY < 0 || myOutY >= myOutSize.GetHeight()) {
            continue;
        }
        for (int x = 0; x < myImgPos.GetWidth(); x++) {
            int myOutX = myImgPos.GetX() + x;
            if (myOutX < 0 || myOutX >= myOutSize.GetWidth()) {
                continue;
            }
            int mySrc = y * myImgPos.GetWidth() + x;
            int myDst = myOutY * myOutSize.GetWidth() + myOutX;
            myOutRGB[myDst * 3] = myRGB[mySrc * 3];
            myOutRGB[myDst * 3 + 1] = myRGB[mySrc * 3 + 1];
            myOutRGB[myDst * 3 + 2] = myRGB[mySrc * 3 + 2];
            myOutAlpha[myDst] = myAlpha != nullptr ? myAlpha[mySrc] : 255;
        }
    }
    *bmp = myOut;

    return true;
}

bool vrLayerRasterGDAL::GetData(wxBitmap* bmp, const vrRealRect& coord, double pxsize, const vrRender* render,
                                vrLabel* label) {
    // get extent of raster
    vrRealRect myImgExtent;
    if (!GetExtent(myImgExtent)) {
        return false;
    }

    // compute visible part, position for raster
    wxRect myImgInfo;
    wxRect myImgPos;

    if (!_ComputeDisplayPosSize(m_imgPxSize, myImgExtent, coord, pxsize, myImgInfo, myImgPos)) {
        wxLogMessage("Raster %s invalid. Maybe outside the display", m_fileName.GetFullName());
        return false;
    }

    // raster inside display
    unsigned char* myimgdata = nullptr;
    if (!_GetRasterData(&myimgdata, wxSize(myImgPos.GetWidth(), myImgPos.GetHeight()), myImgInfo, render)) {
        wxASSERT(myimgdata == nullptr);
        return false;
    }

    wxImage myImg(myImgPos.GetWidth(), myImgPos.GetHeight());
    myImg.SetData(myimgdata, false);
    if (!myImg.IsOk()) {
        wxLogError("Creating raster failed");
        return false;
    }

    unsigned char* mynodata = nullptr;
    if (_GetRasterNoData(&mynodata, wxSize(myImgPos.GetWidth(), myImgPos.GetHeight()), myImgInfo, render)) {
        wxASSERT(mynodata != nullptr);
        myImg.SetAlpha(mynodata, false);
    }

    // user transparency
    int myUserTransparency = 255 - (render->GetTransparency() * 255 / 100);
    if (myUserTransparency != 255) {
        bool bTransparancyAdded = false;
        if (!myImg.HasAlpha()) {
            myImg.SetAlpha();
            bTransparancyAdded = true;
        }
        wxImagePixelData data(myImg);
        wxImagePixelData::Iterator row(data);
        for (int y = 0; y < myImgPos.GetHeight(); y++) {
            wxImagePixelData::Iterator col = row;
            for (int x = 0; x < myImgPos.GetWidth(); x++, ++row) {
                if (bTransparancyAdded || row.Alpha() != 0) {
                    row.Alpha() = myUserTransparency;
                }
            }
            row = col;
            row.OffsetY(data, 1);
        }
    }

    // drawing the image on the passed bmp
    wxMemoryDC dc(*bmp);
    dc.DrawBitmap(myImg, myImgPos.GetX(), myImgPos.GetY(), true);
    return true;
}

bool vrLayerRasterGDAL::GetPixelValue(double coordx, double coordy, wxArrayDouble& values) {
    values.Clear();

    // is coordinate inside raster
    vrRealRect myRasterExtent;
    if (!GetExtent(myRasterExtent)) {
        return false;
    }
    wxPoint2DDouble myPoint(coordx, coordy);
    if (!myRasterExtent.Contains(myPoint)) {
        return false;
    }

    // convert real coord to pixel coord: the pixel containing the point. Truncated, not rounded: a point in the
    // right (or lower) half of a pixel belongs to that pixel, not to the next one.
    wxASSERT(m_dataset);
    double myGeoTransform[6];
    if (m_dataset->GetGeoTransform(myGeoTransform) != CE_None || myGeoTransform[1] == 0 || myGeoTransform[5] == 0) {
        return false;
    }
    int pxcoordx = static_cast<int>(std::floor((coordx - myGeoTransform[0]) / myGeoTransform[1]));
    int pxcoordy = static_cast<int>(std::floor((coordy - myGeoTransform[3]) / myGeoTransform[5]));
    // the right and bottom edges of the extent belong to the last column / row
    pxcoordx = wxMax(0, wxMin(pxcoordx, m_dataset->GetRasterXSize() - 1));
    pxcoordy = wxMax(0, wxMin(pxcoordy, m_dataset->GetRasterYSize() - 1));

    // get data for all bands
    int myRasterCount = m_dataset->GetRasterCount();
    void* pData = CPLMalloc(GDALGetDataTypeSizeBytes(GDT_Float32) * myRasterCount);

    if (m_dataset->RasterIO(GF_Read, pxcoordx, pxcoordy, 1, 1, pData, 1, 1, GDT_Float32, myRasterCount, nullptr, 0, 0,
                            0) != CE_None) {
        wxLogMessage("Error reading value at pixel (%d, %d) in %s", pxcoordx, pxcoordy, m_fileName.GetFullName());
        if (pData != nullptr) {
            CPLFree(pData);
            pData = nullptr;
        }
        return false;
    }
    double myVal;
    for (int i = 0; i < myRasterCount; i++) {
        myVal = _ReadGDALValueToDouble(pData, GDT_Float32, i);
        // NoData of this band, if any (a value of 0 is valid when the band has no NoData)
        int myHasNoData = 0;
        double myNoData = m_dataset->GetRasterBand(i + 1)->GetNoDataValue(&myHasNoData);
        if (myHasNoData != 0) {
            // compared as read (GDT_Float32)
            bool myIsNoData = std::isnan(myNoData) ? std::isnan(myVal)
                                                    : wxIsSameDouble(myVal, static_cast<float>(myNoData));
            if (myIsNoData) {
                CPLFree(pData);
                values.Clear();
                return false;
            }
        }
        values.Add(myVal);
    }
    CPLFree(pData);
    return true;
}

bool vrLayerRasterGDAL::BuildOverviews(const wxArrayInt& factors, vrOVERVIEW_TYPE type, GDALProgressFunc progress,
                                       void* pfProgressData) {
    wxASSERT(m_dataset);
    int* myInts = new int[factors.GetCount()];
    for (unsigned int i = 0; i < factors.GetCount(); i++) {
        myInts[i] = factors.Item(i);
    }

    // overviews in .aux (RRD) files, only for this call and this thread: the previous value is restored
    const char* myPrevious = CPLGetThreadLocalConfigOption("USE_RRD", nullptr);
    CPLString myPreviousValue = myPrevious != nullptr ? myPrevious : "";
    bool bHadPrevious = myPrevious != nullptr;
    CPLSetThreadLocalConfigOption("USE_RRD", "YES");
    CPLErr myErr = m_dataset->BuildOverviews(vrOVERVIEW_TYPE_NAME[type].mb_str(), factors.GetCount(), myInts, 0,
                                             nullptr, progress, pfProgressData);
    CPLSetThreadLocalConfigOption("USE_RRD", bHadPrevious ? myPreviousValue.c_str() : nullptr);
    wxDELETEA(myInts);
    if (myErr == CE_None) {
        return true;
    }

    wxLogError("%s", CPLGetLastErrorMsg());
    return false;
}

bool vrLayerRasterGDAL::IsContinuousData() {
    if (m_dataset == nullptr || m_dataset->GetRasterCount() != 1) {
        return false;
    }
    GDALRasterBand* myBand = m_dataset->GetRasterBand(1);
    return myBand->GetColorTable() == nullptr && GDALGetDataTypeSizeBits(myBand->GetRasterDataType()) > 8;
}

bool vrLayerRasterGDAL::HasOverviews() {
    wxASSERT(m_dataset);

    GDALRasterBand* myBand = m_dataset->GetRasterBand(1);
    wxASSERT(myBand);

    return myBand->GetOverviewCount() > 0;
}

bool vrLayerRasterGDAL::GetMetadata(wxArrayString& names, wxArrayString& values, const wxString& domain) {
    wxASSERT(m_dataset);
    names.Clear();
    values.Clear();

    // get metadata for dataset and then for each band
    for (unsigned int i = 0; i < m_dataset->GetRasterCount() + 1; i++) {
        const char* const* pmyMetadata;
        if (i == 0) {
            pmyMetadata = m_dataset->GetMetadata(domain);
        } else {
            pmyMetadata = m_dataset->GetRasterBand(i)->GetMetadata(domain);
        }

        if (CSLCount(pmyMetadata) == 0) {
            continue;
        }

        if (pmyMetadata) {
            bool bHasWrongStruture = false;
            while (*pmyMetadata != nullptr) {
                wxString myMetadataTxt(*pmyMetadata);
                myMetadataTxt.Replace(_T("\n"), _T(" "));

                wxArrayString myTokens;
                myTokens = wxStringTokenize(myMetadataTxt, "=");
                if (myTokens.GetCount() != 2) {
                    myTokens.Clear();
                    myTokens = wxStringTokenize(myMetadataTxt, ":");
                    if (myTokens.GetCount() != 2) {
                        wxLogMessage(myMetadataTxt);
                        bHasWrongStruture = true;
                        pmyMetadata++;
                        continue;
                    }
                }

                if (i > 0) {
                    names.Add(wxString::Format(_T("B%d-"), i) + myTokens[0]);
                } else {
                    names.Add(myTokens[0]);
                }

                values.Add(myTokens[1]);
                pmyMetadata++;
            }

            if (bHasWrongStruture) {
                wxLogWarning(_("Some metadata weren't fetched! wrong structure."));
            }
        }
    }

    return names.GetCount() != 0;
}

vrLayerRasterEGRID::vrLayerRasterEGRID() {}

vrLayerRasterEGRID::~vrLayerRasterEGRID() {}

wxFileName vrLayerRasterEGRID::GetDisplayName() {
    wxFileName myName(GetFileName().GetPath());
    return myName;
}
