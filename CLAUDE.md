# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project

vroomGIS is a C++ GIS toolkit: a static library (`vroomgis/`) built on GDAL/OGR for data access and wxWidgets for the GUI, plus three sample apps (`app/vroomloader`, `app/vroomdrawer`, `app/vroomtwin`) that link it. The project compiles as C++17, but GDAL and Arrow from ConanCenter are C++20 binaries, so every Conan command needs the `cppstd` overrides shown below. With MSVC, use `=20` instead of `=gnu20`.

## Build and test

```bash
# Dependencies (Conan 2) and configure/build. The output goes to build/Release.
conan install . --build=missing -s 'gdal/*:compiler.cppstd=gnu20' -s 'arrow/*:compiler.cppstd=gnu20'
cmake --preset conan-release
cmake --build --preset conan-release

# All tests (GUI tests need a display; use xvfb-run when headless)
ctest --preset conan-release --output-on-failure
xvfb-run -a ctest --preset conan-release --output-on-failure

# One test or suite. gtest_discover_tests registers each test as Suite.Name.
ctest --preset conan-release -R 'vrRealRect.*' --output-on-failure
# Or run the gtest binary directly from test/src, the working directory ctest uses:
(cd test/src && ../../build/Release/test/Unittest --gtest_filter='Suite.Name')
```

- Conan options: `-o build_tests=False` and `-o build_apps=False`. Add `-s build_type=Debug` for a debug build, which uses the `conan-debug` preset.
- CI (`.github/workflows/linux-build.yml`, Ubuntu 24.04 / gcc 13) runs the whole suite under `xvfb-run`. `test/src/main.cpp` starts a real GUI `wxApp` (`wxEntryStart`): `wxInitialize()` alone leaves GTK uninitialised, and every font/DC/window then crashes. Under wxGTK it first calls `gtk_init_check` itself with retries, because Xvfb on the CI runner sometimes refuses a connection when ctest starts many test processes in parallel. It also turns failed `wxASSERT`s into test failures, since the default handler opens a modal dialog that hangs a headless run.
- Formatting: `.clang-format` (Google-based, 4-space indent, 120 columns, `Type* p` pointer alignment).
- `compile_commands.json` at the repo root is a symlink that CMake creates to the last configured build dir.

## Build-system gotchas

- **Source lists are explicit.** A new library `.cpp` must be added to `VROOMGIS_SRC_FILES` in `vroomgis/CMakeLists.txt`, and a new test file to `src_tests` in `test/CMakeLists.txt`. There is no globbing.
- `vroomgis/src/vrversion.h` is **generated** by `cmake/vrversion.cmake` from git metadata at configure time. It is gitignored; don't edit it by hand.
- `test/src/test_param.h.in` is configured into `test_param.h` in the build dir. It defines `UNIT_TESTING_PATH` (`test/data`) and `UNIT_TESTING_PATH_OUTPUT` (`<build>/output_test_data`). It also does `#define private public` / `#define protected public`, so tests can reach private members.
- `BUILD_VROOMGIS_WITH_CONAN` (ON by default, set by the Conan toolchain) picks how dependencies are found. The non-Conan branch in `vroomgis/CMakeLists.txt` also handles system PNG and wxWidgets from FetchContent.
- `GDAL/` holds the source of a custom GDAL raster driver for the ColtopGIS **C2D** format, plus scripts to patch it into a GDAL source tree. It is **not** part of the CMake build. Stock Conan GDAL has no C2D driver.

## Architecture (vroomgis/src)

All classes use the `vr` prefix. The data/display pipeline:

1. **`vrLayerManager`** owns every opened `vrLayer`, shared by all views. `Open(wxFileName)` asks `vrDrivers::GetType(ext)` (`vrdriver.h`, a driver enum plus parallel extension/GDAL-name tables) which layer subclass to create. It also owns the list of `vrViewerLayerManager`s.
2. **`vrLayer`** hierarchy, one class per data kind:
   - `vrLayerVector` → `vrLayerVectorOGR` (shapefiles, memory layers) → `vrLayerVectorC2P` (ColtopGIS SQLite projects)
   - `vrLayerRaster` → `vrLayerRasterGDAL` → `vrLayerRasterEGRID` and `vrLayerRasterC2D` (coltop rasters)

   Each layer draws itself into a `wxDC`/image through virtual `_Draw*` / `_GetRasterData` methods.
3. **`vrRenderer`** ties one `vrLayer` to a **`vrRender`** (style: `vrRenderVector`, `vrRenderRaster`, `vrRenderRasterColtop`, `vrRenderVectorC2PDips/Poly`) and an optional **`vrLabel`** (`vrLabelC2P`). It also holds the visible and in-edition flags. Renderers cache derived data such as colours; when a style changes, that cache must be reset (see recent C2P commits).
4. **`vrViewerLayerManager`** (a `wxEvtHandler`) is one view: an ordered `vrArrayRenderer`, plus the `vrViewerDisplay` and an optional `vrViewerTOC`. `Reload()` renders each visible renderer into its own `wxImage` (images, not bitmaps, for thread safety). With `SetEngineThreaded(true)` it does this on threads, then merges the images into the display bitmap. Wrap batch changes in `FreezeBegin()`/`FreezeEnd()` to avoid repeated reloads. Zoom/extent/selection/edition state lives here too.
5. **`vrViewerDisplay`** (`wxPanel`) holds the map bitmap, `vrCoordinate` (world↔pixel, `vrRealRect` extents), the active **`vrDisplayTool`** (Pan/Zoom/ZoomOut/Select/Sight/Edit/EditLine/Modify), `vrRubberBand` and `vrViewerOverlay`s. Tools don't modify data directly. They send the `vrEVT_TOOL_*` events declared in `vrevent.h`, which the host app handles. `vrEVT_VLM_RELOAD` triggers a reload.
6. **`vrViewerTOC`** (`vrViewerTOCList` / `vrViewerTOCTree`) is the layer list widget bound to a viewer layer manager.

Editing: `vrShapeEditor` (Point, Line, and Polygon, which derives from Line) builds OGR geometries from tool clicks. vroomDrawer is the main consumer. Other helpers: `vrOperationVectorProfiler` (profiles along lines), `vrSerialize`, `vrPerformance` (perf log via `StartPerfMonitor`), `vrProgress`/`tmPercent`.

Raster tools: `vrDEMOperations` (merge DEMs, hillshade) and `vrReprojection` write GeoTIFFs with the GDAL utilities through `vrTempOutput`, and return errors with `GetLastError()` instead of logging them. Their dialogs are in `src/dialogs/` (include them as `"dialogs/vrdemmerge_dlg.h"`). The dialogs only collect and check the parameters: the host app runs the operation, shows the progress and adds the layer.

Layer description: `vrLayerInfo::Create(layer)` returns a `vrLayerInfoRaster` or a `vrLayerInfoVector`; `GetItems()` gives the names and values displayed by `vrLayerInfoDlg` ("Properties..." in the TOC). `vrReprojection::RasterInfo` is an alias of `vrLayerInfoRaster`. The TOCs append "Properties..." themselves, after the menu returned by `CreateContextualMenu()`: applications deriving it have nothing to add.

The sample apps show the expected wiring: create one `vrLayerManager`, then one `vrViewerLayerManager` per display/TOC pair, `Open` files on the manager, then `Add` the layers to a viewer with a render.

## Tests

The tests are GoogleTest (`test/src`, single `Unittest` executable). `main.cpp` calls `wxInitialize()`. Display-dependent tests use `FakevrViewerDisplay` (`fake_vrviewerdisplay.h`) to set a window size without a real window. Test data lives in `test/data`. `test/app/drawspeedtest` is a separate drawing benchmark app, built when tests are on.
