/***************************************************************************
 vrdriver.h
 List of supported drivers and misc function for them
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

#ifndef _VRDRIVER_H
#define _VRDRIVER_H

#include "wx/wxprec.h"

#ifndef WX_PRECOMP

#include <wx/wx.h>

#endif

enum vrDRIVERS_FLAG {
    vrDRIVERS_FLAG_GENERIC = 0x0010,
    vrDRIVERS_FLAG_COLTOP = 0x0020,

    vrDRIVERS_FLAG_ALL = (vrDRIVERS_FLAG_GENERIC | vrDRIVERS_FLAG_COLTOP)
};

enum vrDRIVERS_TYPE {
    vrDRIVER_UNKNOWN = -1,
    vrDRIVER_VECTOR_SHP = 0,
    vrDRIVER_VECTOR_C2P,
    vrDRIVER_VECTOR_MEMORY,
    vrDRIVER_RASTER_TIFF,
    vrDRIVER_RASTER_JPEG,
    vrDRIVER_RASTER_ESRIGRID,
    vrDRIVER_RASTER_C2D,
    vrDRIVER_RASTER_EASC,
    vrDRIVER_RASTER_SGRD7,
    vrDRIVER_RASTER_WMS,
    vrDRIVER_RASTER_MEMORY,
    vrDRIVER_USER_DEFINED
};

// The three tables below are indexed by vrDRIVERS_TYPE: they must have one entry per type (checked below).
static const wxString vrDRIVERS_EXTENSION[] = {
    "*.shp",         // vrDRIVER_VECTOR_SHP
    "*.c2p",         // vrDRIVER_VECTOR_C2P
    "*.memory",      // vrDRIVER_VECTOR_MEMORY
    "*.tif;*.tiff",  // vrDRIVER_RASTER_TIFF
    "*.jpg;*.jpeg",  // vrDRIVER_RASTER_JPEG
    "*.adf",         // vrDRIVER_RASTER_ESRIGRID
    "*.c2d",         // vrDRIVER_RASTER_C2D
    "*.asc",         // vrDRIVER_RASTER_EASC
    "*.grd",         // vrDRIVER_RASTER_SGRD7
    "*.xml",         // vrDRIVER_RASTER_WMS
    "",              // vrDRIVER_RASTER_MEMORY (no file)
    "*.*"            // vrDRIVER_USER_DEFINED
};

const wxString vrDRIVERS_GDAL_NAMES[] = {"ESRI Shapefile", "SQLite", "Memory", "GTiff", "JPEG", "AIG",
                                         "C2D",            "AAIGrid", "GS7BG", "WMS",   "MEM",  ""};

const wxString vrDRIVERS_NAMES[] = {"Shapefiles",
                                    "ColtopGIS project",
                                    "Memory vector",
                                    "Tiff",
                                    "JPEG",
                                    "ESRI's binary GRID",
                                    "ColtopGIS",
                                    "ESRI ASCII grid",
                                    "Surfer 7 Binary Grid",
                                    "Web Map Services",
                                    "Memory raster",
                                    "User defined"};

static_assert(sizeof(vrDRIVERS_EXTENSION) / sizeof(vrDRIVERS_EXTENSION[0]) == vrDRIVER_USER_DEFINED + 1,
              "vrDRIVERS_EXTENSION must have one entry per vrDRIVERS_TYPE");
static_assert(sizeof(vrDRIVERS_GDAL_NAMES) / sizeof(vrDRIVERS_GDAL_NAMES[0]) == vrDRIVER_USER_DEFINED + 1,
              "vrDRIVERS_GDAL_NAMES must have one entry per vrDRIVERS_TYPE");
static_assert(sizeof(vrDRIVERS_NAMES) / sizeof(vrDRIVERS_NAMES[0]) == vrDRIVER_USER_DEFINED + 1,
              "vrDRIVERS_NAMES must have one entry per vrDRIVERS_TYPE");

class vrDrivers {
  public:
    wxString GetWildcards(const vrDRIVERS_FLAG& flags = vrDRIVERS_FLAG_GENERIC);

    wxString GetSpecificWildcards(const wxArrayInt& types);

    wxString GetWildcardsRaster();

    wxString GetWildcardsVector();

    vrDRIVERS_TYPE GetType(const wxString& extension);

    bool IsSupported(const wxString& extension);
};

#endif
