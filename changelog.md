# Changelog
All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## v1.3.XXX - Unreleased

### Added
- Tree TOC: groups can be renamed and removed (their layers are kept) from the contextual menu, and added from the empty area of the tree.
- Tree TOC: `GetStructure()`, `SetStructure()` and `ClearGroups()`, to save and restore the groups.
- Tree TOC: dropping a layer or a group on the empty area moves it out of its group, at the end.
- Tree TOC: icon for the type of layer (points, lines, polygons, image, elevation, C2D, WMS). Applications can add their own with `AddLayerImage()` and `GetLayerImage()`.
- Raster tools, backported from ColtopGIS: merging DEMs and creating hillshades (`vrDEMOperations`), reprojecting rasters (`vrReprojection`), with their dialogs (`vrDEMMergeDlg`, `vrHillshadeDlg` and `vrReprojectDlg` in `dialogs/`) (#12).
- TOC: "Properties..." in the contextual menu of a layer displays its description (`vrLayerInfo`, `vrLayerInfoRaster`, `vrLayerInfoVector` and `vrLayerInfoDlg`)(#13).
- A warning is displayed when a layer is added with a coordinate system different from the other layers (`vrLayer::GetSpatialRef()`).
- `vrTempOutput`: writes a raster into a temporary file, an existing output is only replaced once the new one is complete.

### Changed
- Tree TOC: the visibility is a check box displayed before the icon, for the layers and the groups. Clicking on the icon no longer changes the visibility.
- Tree TOC: hiding a group no longer changes the check boxes of its layers. `vrRenderer::GetVisible()` is the check box of the layer, `vrRenderer::IsDisplayed()` also takes the hidden groups into account.
- Tree TOC: the contextual menu of a group is created by `CreateGroupContextualMenu()`. `CreateContextualMenu()` is no longer called with a null renderer.
- Tree TOC: `SymbologyModified()` is also called when a group is added, renamed or removed.

### Fixed
- Tree TOC: position of a layer added while the tree contains groups.


## v1.2.648 - 2026-12-20

### Added
- Linux build and GitHub Actions CI, with the full test suite run under Xvfb.

### Changed
- Build system moved to Conan 2 (Conan now optional); wxWidgets 3.3.4 and GDAL 3.13.3.
- Better vroomDrawer toolbar on macOS.

### Fixed
- Polygon editor now builds a valid, closed OGR ring.
- C2P renderers reset their colour cache when colours change.
- Raster pixel lookup and NoData handling (`vrLayerRasterGDAL`).
- Crashes in the Pan tool, in `vrRenderer` with unsupported C2P layers, and an out-of-bounds read in the layer manager.
- Rectangle intersection and union with a positive height.
- High, medium and low severity bugs (#8, #9, #10).


## v1.1.615 - 2025-07-20 (Not released)

### Added
- SVG images for the program icon, the TOC and the logo; about box.
- Version information for the vroomgis library.
- GitHub Actions CI and code coverage support.
- Doxygen documentation with the "Doxygen Awesome" theme.

### Changed
- wxWidgets 3.3.0 and GDAL 3.10.3.
- Simplified CMake scripts.
- Unit tests working again, split into individual tests.
- `NULL` replaced by `nullptr`; unused scripts removed.

### Fixed
- Version generation.

## v1.0 (Pré-version - not released)
<!--ignore, too old-->
