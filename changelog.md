# Changelog
All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## v1.3.XXX - Unreleased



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
