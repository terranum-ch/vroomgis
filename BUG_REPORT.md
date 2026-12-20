# vroomGIS — Bug and Error Report

Scope: static review of the library sources in `vroomgis/src` (about 8,000 lines), with spot checks against the sample apps and tests. Nothing was changed. Nothing was compiled or run for this review.

**Update:** the issues were then fixed: High #1–#4 in the `close #4` to `close #7` commits and #5–#11 in `8676198`, Medium in `349a8c6`, Low in the working tree (not committed yet). Each item ends with a **Status** line describing the fix and the tests that cover it. Every new test was checked against the code before its fix (it fails or crashes there), except where noted.

| Severity | Fixed | Not fixed |
|---|---|---|
| High (1–11) | 11 | 0 |
| Medium (12–27) | 15 | 1 (#26) |
| Low (28–42) | 15 | 0 |

Severity scale:
- **High**: crash, memory corruption, or a feature visibly broken in normal use.
- **Medium**: wrong result, a leak, or a crash in less common but realistic situations.
- **Low**: an edge case, code that is fragile or misleading, or an assert that only fires in debug builds.

---

## High

### 1. `vrRealRect::Intersect` / `Union` reject every rectangle with a positive height
**Summary:** For a rectangle with positive height, the validity test is inverted, so the method always returns an empty rectangle.
**Location:** `vrrealrect.cpp:46-64`, `vrrealrect.cpp:78-96`
For `m_height >= 0` the code computes `top = max(y)` and `bottom = min(y+h)`. A valid intersection then has `top <= bottom`, but the next check, `if (top < bottom) return myIntersect;`, is written for the negative-height case and discards it. `Union` has the same problem. The tests (`test_vrrealrect.cpp`) only use negative heights, so this is not caught. Any extent with a positive height fails: `vrCoordinate::AddLayersExtent` logs "union failed", and `_ComputeDisplayPosSize` hides the raster.

**Status: Fixed.** The validity test depends on the sign of the height, in `Intersect` and `Union`.
**Tests:** `RealRect.IntersectPositiveHeight`, `IntersectPositiveHeightInside`, `OutsideIntersectPositiveHeight`, `UnionNegativeHeight`, `UnionPositiveHeight`

### 2. `vrViewerLayerManager::GetRenderer(index)` reads out of bounds when there are no renderers
**Summary:** `index > GetCount() - 1` wraps around when the count is 0, so the bounds check passes and `Item(index)` is read from an empty array. When the method does return `nullptr`, callers don't check it.
**Location:** `vrviewerlayermanager.cpp:355-365`
`m_renderers.GetCount()` is unsigned. With an empty array, `0 - 1` becomes `UINT_MAX`, `index > UINT_MAX` is never true, and the code reaches `m_renderers.Item(index)`. When the array is not empty, a `wxNOT_FOUND` index is caught, but the method returns `nullptr` and most callers dereference that result without a check. For example, `vrViewerTOCList::OnSetTransparency` and `vrViewerTOCTree::_SetVisible` only assert, then call `GetRenderer(...)->...`.

**Status: Fixed.** `GetRenderer` checks `index >= GetCount()`. The TOC handlers (`SetColorPen`, `SetWidth`, `SetBrushStyle`, `SetColorBrush`, `OnSetTransparency`, `_SetVisible`) check the returned renderer for null.
**Tests:** `ViewerLayerManager.GetRenderer`, `ViewerLayerManager.GetRendererEmpty`

### 3. `vrRenderer` leaves `m_render` uninitialized for an unsupported C2P layer type
**Summary:** If a C2P layer is neither DIP nor POLYGON, `m_render` is never assigned, and the destructor then deletes a garbage pointer.
**Location:** `vrrenderer.cpp:142-151`, `vrrenderer.cpp:171-176`
The `else` branch only logs an error. `m_render` is not set to `nullptr`, so `wxDELETE(m_render)` in the destructor, and any `GetRender()->...` call, is undefined behaviour. `GetActiveLayerType()` just casts the layer index (`c2p 2`, `c2p 3`…) to `CT_LAYER_TYPE`, so an index of 2 or more lands here.

**Status: Fixed.** `m_render` and `m_label` start as `nullptr`. An unsupported C2P layer type logs a message and gets a default `vrRenderVector`. The C2P `_DrawPoint` / `_DrawPolygon` return when the render isn't a C2P render.
**Tests:** `RendererC2P.DefaultRenderForEachLayerType`, `UnsupportedLayerTypeGetsDefaultRender`, `DrawUnsupportedLayerTypeDoesNotCrash`

### 4. Pan tool crashes when the display has no bitmap
**Summary:** `vrDisplayToolPan::MouseDown` dereferences `GetBitmapRef()` without checking it, and that bitmap is `nullptr` while nothing is displayed.
**Location:** `vrdisplaytool.cpp:339-349`
`m_bmp` is `nullptr` before any layer is shown, and when every layer is hidden (`_Reload` calls `SetBitmap(nullptr)`). A `wxASSERT` protects only debug builds. In release, `myDisplayBmpRef->GetSubBitmap(...)` dereferences a null pointer.

**Status: Fixed.** `MouseDown` returns false when the display has no valid bitmap. A previous pan bitmap is deleted before a new pan starts, and the destructor deletes it too.
**Tests:** `DisplayToolPan.MouseDownWithoutBitmap`, `MouseDownTwiceWithBitmap`

### 5. Vector drawing crashes on features with a NULL geometry
**Summary:** `vrLayerVectorOGR::GetData` and `GetGeometryType` call `GetGeometryRef()->getGeometryType()` without a null check.
**Location:** `vrlayervector.cpp:632`, `vrlayervector.cpp:153`
Shapefiles and memory layers can hold features without a geometry. Such a feature crashes the whole redraw. The null check inside `_DrawLine` comes too late, because the dereference happens before the call.

**Status: Fixed.** `GetGeometryType` uses the first feature that has a geometry. `GetData` skips features without a geometry.
**Tests:** `LayerVectorOGR.FeatureWithoutGeometry`

### 6. A polygon from the shape editor leaks, and the editor is left with no geometry
**Summary:** `vrShapeEditorPolygon::GetGeometryRef()` returns a newly allocated polygon, which callers treat as a borrowed reference, and it also destroys `m_geometry`.
**Location:** `vrshapeeditor.cpp:184-207`; caller `app/vroomloader/src/frame.cpp:778`
`vrLayerVectorOGR::AddFeature` → `OGRFeature::SetGeometry` copies the geometry, so the returned polygon is never freed. On top of that, `m_geometry` becomes `nullptr`, so a second call to `GetGeometryRef()`, `AddVertex()` or `DrawShapeEdit()` dereferences null in release. The base and line versions return an owned reference instead, so the API contract is inconsistent.

**Status: Fixed.** The editor owns the built polygon (`m_polygon`): `GetGeometryRef()` returns a borrowed reference, rebuilt at each call, and keeps `m_geometry`. The destructor frees it.
**Tests:** `ShapeEditorPolygon.TooFewVertex`, `GetGeometryRefKeepsEditing`

### 7. Two-band rasters are displayed from uninitialized memory
**Summary:** `_GetRasterData` handles 1 band and 3 or more bands only. With exactly 2 bands it returns `true` with an uninitialized `malloc` buffer.
**Location:** `vrlayerraster.cpp:186-366`
The buffer is never filled, so the image shows random garbage. The same thing happens per channel when a band in the first three has a colour interpretation other than Undefined, Red, Green or Blue (`offs = -1`): that channel is never written.

**Status: Fixed.** The buffer is allocated with `calloc`, a raster without band is an error, and rasters with 1 or 2 bands use the one-band path.
**Tests:** `RasterDrawGDAL.TwoBands`

### 8. Palette rasters crash on indices outside the colour table
**Summary:** `pal->GetColorEntry(val)` can return `nullptr`, and the result is dereferenced without a check.
**Location:** `vrlayerraster.cpp:226-238`
A pixel value at or above the colour-table size, for example a NoData value of 255 with a 16-entry palette, makes `GetColorEntry` return `nullptr`. `color->c1` then crashes.

**Status: Fixed.** A palette index outside the colour table is drawn in white. Bands whose interpretation isn't R, G or B fall back to their band order.
**Tests:** `RasterDrawGDAL.PaletteIndexOutsideColourTable`, `ThreeBandsWithoutRGBInterpretation`

### 9. `_HasStat()` treats a minimum or maximum of 0 as "no statistics"
**Summary:** Many rasters (for example 0–255 or 0–N) have a legitimate minimum of 0, so their statistics are recomputed on every redraw.
**Location:** `vrlayerraster.cpp:506-508`
`return !(m_oneBandMin == 0 || m_oneBandMax == 0);`. With such data, `_ComputeStat()` runs, and possibly `ComputeStatistics()`, each time the raster is drawn. A raster that is entirely 0 can never be drawn, because statistics fail every time. Use a separate "stats computed" flag instead.

**Status: Fixed.** A new `m_oneBandHasStat` flag, set when the statistics are computed and reset on close, replaces the test on the values.
**Tests:** `RasterDrawGDAL.StatisticsWithMinimumZero`

### 10. Threaded engine: the transparency loop crashes on images without alpha
**Summary:** `vrLayerRasterGDAL::GetDataThread` writes `row.Alpha()` on an image that may have no alpha channel.
**Location:** `vrlayerraster.cpp:702-716`
`GetData` (lines 813-818) calls `myImg.SetAlpha()` before the loop. `GetDataThread` does not, so when the user sets a transparency on a raster that has no NoData mask, the loop dereferences a null alpha buffer.

**Status: Fixed.** `GetDataThread` adds an alpha channel when the image has none, as `GetData` does. The code was later replaced by the fix of #19.
**Tests:** `RasterDrawGDAL.ThreadedDrawWithTransparency`

### 11. Threaded engine on Linux: clipping arithmetic always gives 0
**Summary:** `bmp->GetHeight() - bmp->GetHeight()` and `bmp->GetWidth() - bmp->GetWidth()` are always 0.
**Location:** `vrlayerraster.cpp:751-759`
The intent was `bmp->GetHeight() - myImgPos.y` (and the same for x). As written, when the image overflows the bitmap, its alpha area collapses to 0 instead of being clipped.

**Status: Fixed.** The clipping uses the destination size minus the position. The Linux-only code was later removed by the fix of #19.

---

## Medium

### 12. `vrViewerLayerManager` assumes a TOC and a display, though both are optional
**Summary:** `FreezeBegin/FreezeEnd`, `Select` and `Reload` dereference `m_toc` / `m_display` without checking them, even though the constructor accepts `nullptr` for both.
**Location:** `vrviewerlayermanager.cpp:295`, `386-407`, `108`, `438`, `512`, `589`, `698`
The constructor explicitly supports `toc == nullptr` (no error is logged) and `viewer == nullptr`. CLAUDE.md recommends wrapping batch changes in `FreezeBegin/FreezeEnd`, yet doing so without a TOC crashes in release.

**Status: Fixed.** Null-display guards in `InitializeExtent`, `ZoomOut`, `Zoom`, `Select`, `Reload` and `_GetLayersExtent`. `Select`, `FreezeBegin` and `FreezeEnd` handle a missing TOC, and `Select` checks `wxNOT_FOUND`.
**Tests:** `ViewerLayerManager.WithoutTocAndDisplay`

### 13. C2P colour caches are not reset when the transparency changes, or after deserialization
**Summary:** `GetDipColour` / `GetPolyColour` cache a colour that includes the alpha value, but `SetTransparency` and `Serialize` (load) don't reset that cache.
**Location:** `vrrendervectorc2p.cpp:56-68` (override commented out), `123-150`, `173-191`, `249-276`
The cached colour carries the transparency that was current when it was cached. After a transparency change, layers whose features share a family ID keep drawing with the old alpha. Loading `m_dipColours.Item(0).m_colour` through `Serialize` doesn't reset the cache either. This is the same class of bug as recent commit 6ea2437. Also, the fallback path ("family not found") returns the default colour **without** applying transparency.

**Status: Fixed.** The Dips and Poly renders override `SetTransparency` to reset their colour cache, and reset it after `Serialize` loads. The default colour (family not found) gets the transparency too.
**Tests:** `RenderVectorC2PDips.TransparencyResetsColourCache`, `RenderVectorC2PPoly.TransparencyResetsColourCache`, `RenderVectorC2PDips.SerializeResetsColourCache`

### 14. C2D raster: memory leaks on read errors
**Summary:** If reading the aspect band fails, `mySlopeData` and `*imgdata` leak. If reading the slope band fails, `*imgdata` leaks.
**Location:** `vrlayerrasterc2d.cpp:51-74`
Neither error path frees the RGB buffer or resets it to `nullptr`, so the caller's `wxASSERT(myimgdata == nullptr)` fires. The aspect error path also forgets the slope buffer.

**Status: Fixed.** The error paths free the slope and aspect buffers and the image buffer (set to `nullptr`).

### 15. `vrLayerManager::Open` leaks the layer when opening fails
**Summary:** `myLayer` is allocated with `new` and never deleted when `myLayer->Open()` returns `false`.
**Location:** `vrlayermanager.cpp:105-108`

**Status: Fixed.** The layer is deleted when `Open` fails.
**Tests:** `LayerManager.OpenFailureDoesNotKeepLayer` (passes on the old code too: a leak isn't detected)

### 16. `vrLayerManager::Erase` dereferences a null GDAL driver
**Summary:** `GetDriverByName` can return `nullptr` (for example C2D, which stock Conan GDAL lacks), and the result is only checked with `wxASSERT`.
**Location:** `vrlayermanager.cpp:185-207`
Calling `Erase` on a `.c2d` file with stock GDAL crashes in release builds.

**Status: Fixed.** `Erase` logs an error and returns false when GDAL has no driver.
**Tests:** `LayerManager.EraseWithoutGDALDriver`

### 17. The driver tables don't match the `vrDRIVERS_TYPE` enum
**Summary:** The enum has 12 values (up to `vrDRIVER_USER_DEFINED = 11`), but the extension, GDAL-name and display-name tables have only 11 entries.
**Location:** `vrdriver.h:36-68`
Index 10 (`vrDRIVER_RASTER_MEMORY`) maps to `"*.*"` and `"User defined"`, and index 11 (`vrDRIVER_USER_DEFINED`) is out of bounds. Any code that indexes these tables with those values, such as `Erase` and `GetSpecificWildcards`, reads the wrong entry or past the end of the array. `GetType` also matches by substring (`Find`), so for example `"iff"` resolves to TIFF and `"mem"` resolves to Memory.

**Status: Fixed.** The tables have 12 entries (`MEM` / "Memory raster" and "User defined" added), each checked by a `static_assert`. `GetType` compares the exact extension tokens and skips `USER_DEFINED`.
**Tests:** `Drivers.DriverGetTypeExactExtension`, `DriverTablesMatchTypes`

### 18. Zoom-in on a single click isn't centred on the clicked point
**Summary:** The click rectangle is built as `(x/3, y/3, W/1.5, H/1.5)` instead of `(x - W/3, y - H/3, …)`.
**Location:** `vrdisplaytool.cpp:240-241` (compare with ZoomOut, `298-300`)
The new centre ends up at `W/3 + x/3` rather than `x`, so a click near the edge zooms toward the middle of the view. ZoomOut uses the correct formula.

**Status: Fixed.** The zoom rectangle is centred on the click: `(x - W/3, y - H/3, W/1.5, H/1.5)`.

### 19. The threaded engine draws no vector layers, and raster layers hide everything below them
**Summary:** `vrLayer::GetDataThread` returns `false` for every vector layer, and the raster thread images have no alpha outside Linux.
**Location:** `vrlayer.h:69-72`, `vrlayerraster.cpp:719-725`, `vrviewerlayermanager.cpp:517-524`
Only `vrLayerRasterGDAL` implements `GetDataThread`, so vector layers are never drawn when `SetEngineThreaded(true)` is set, on every platform. The warning dialog only mentions Linux. Outside Linux, each raster image is converted from a `wxBitmap` without alpha, so when the images are merged, each opaque layer image covers the ones below. The rendering is also not actually threaded (`_ReloadThread` runs in sequence).

**Status: Fixed.** The raster `GetDataThread` builds an image of the display size, transparent outside the raster, by copying pixels (no `wxBitmap`). Vector layers implement `GetDataThread`: they are drawn on a black and on a white background to compute the alpha. The Linux warning of `SetEngineThreaded` is removed.
**Tests:** `RasterDrawGDAL.ThreadedDrawIsTransparentOutsideRaster`, `LayerVectorOGR.GetDataThread`

### 20. Profiler: a memory leak, a dangling result, and unchecked inputs
**Summary:** `GetResultLine` leaks one `OGRPoint` per vertex and returns a pointer converted to `bool`. `DoProfile` appends results on each call and does not bounds-check `bandindex`.
**Location:** `vroperationvectorprofiler.cpp:23-40`, `99-111`, `155-167`
- `myLine->addPoint(myPt)` copies the point, so the `createGeometry` result is never destroyed.
- `return myLine;` returns a `bool` and is always `true`.
- `m_zResults` is never cleared, so calling `DoProfile` twice duplicates the results.
- `myValues.Item(bandindex)` has no bounds check.
- The constructor dereferences `geometry` and `raster` before `IsOk()` checks them for null, and it ignores a `GetGeoTransform` failure (an empty array is then indexed with `Item(1)` and `Item(5)`).
- `"%ld"` is used with an `unsigned int` argument.

**Status: Fixed.** The constructor checks the geometry (flattened type) and the raster. `IsOk` requires non-zero pixel sizes. `DoProfile` clears the previous results and checks the band index. `GetResultLine` checks the line type, uses a stack point, and returns true.
**Tests:** `OperationVector.ProfileInvalidInputs`, `ProfileTwiceAndResultLine`

### 21. `vrLayerRaster::GetPixelWidth/GetPixelHeight` index an empty array
**Summary:** When `GetGeoTransform` fails, the array is empty, but `[1]` / `[5]` are still read.
**Location:** `vrlayerraster.cpp:89-99`

**Status: Fixed.** Both return 0 when `GetGeoTransform` fails.
**Tests:** `RasterDrawGDAL.PixelSizeWithoutGeoTransform`

### 22. TOC tree identifies layers by display name
**Summary:** `_TreeToIndex`, `_IndexToTree`, `_SearchIntoViewerLayerManager` and `Remove` match tree items to renderers by text, so two layers with the same display name get mixed up.
**Location:** `vrviewertoc.cpp:507-549`, `700-708`, `1005-1018`
`vrLayerVectorC2P::GetDisplayName()` returns `"DIPS"` or `"POLYGONS"` for **every** C2P project, and two shapefiles with the same name in different folders also collide. Visibility, style, removal and reordering then apply to the wrong layer. Storing the renderer pointer in `vrViewerTOCTreeData` would avoid this.

**Status: Fixed.** Each tree item stores its `vrRenderer*`. Layers are found by renderer (`_TreeToIndex`, `_RendererToTree`, `Remove`, `SetEditStyle`, `SetNormalStyle`). Groups are still matched by name.
**Tests:** `ViewerTOCTree.LayersWithSameName`

### 23. TOC tree: drag and drop leaves the renderer order wrong or triggers an assert
**Summary:** `_MoveLayer` calls `_ReorderFromTree` while the original item is still in the tree. Dragging into a group never reorders the renderers.
**Location:** `vrviewertoc.cpp:626-643`, `870-918`
Moving a layer downward makes `_FillTreeList` see both the original and the copy (same name), so it computes a target index of `count`, and `vrViewerLayerManager::Move` asserts `newpos < count`. In the group branch `_ReorderFromTree` is commented out, so the drawing order no longer matches the tree. Dropping a group onto one of its own descendants copies it into itself and then deletes the drop target.

**Status: Fixed.** The original item is deleted before reordering, and a moved group keeps its content. `_ReorderFromTree` moves every renderer to its position in the tree. A drop into a group reorders the layers. Dropping a group into its own content is refused.
**Tests:** `ViewerTOCTree.DragLayerDown`, `DragLayerUp`, `DragLayerIntoGroup`, `DragGroupOnLayerKeepsContent`, `DragGroupIntoItsContent` (skipped on GTK: the test program doesn't initialise it)

### 24. TOC tree: the context menu leaks
**Summary:** `OnItemRightDown` never deletes the `wxMenu` returned by `CreateContextualMenu`.
**Location:** `vrviewertoc.cpp:761-764` (the list version deletes it, `vrviewertoc.cpp:289`)

**Status: Fixed.** The menu is deleted after `PopupMenu`.

### 25. `vrLayerVectorC2P::GetExtent` includes NoData (-9999) points
**Summary:** The code that filtered NoData points out of the extent is commented out, and `OGRLayer::GetExtent` is used directly.
**Location:** `vrlayervectorc2p.cpp:310-346`
DIP features stored at `GetNoDataValue()` (-9999, -9999) stretch the layer extent, so "zoom to fit" zooms far out. If this is intentional, `GetNoDataValue()` and the comment are now misleading.

**Status: Fixed.** For point layers, the extent merges the points that aren't (-9999, -9999), with the 0–1000 default when none is left. The old commented-out code was removed.
**Tests:** `RendererC2P.ExtentWithoutNoDataPoints`

### 26. `vrLayerVectorC2P::Open` ignores `readwrite`
**Summary:** The file is always opened with `GDAL_OF_UPDATE`, so read-only `.c2p` files fail to open.
**Location:** `vrlayervectorc2p.cpp:222`
The SQLite driver lookup (`myDriver`) is only used for the null check; it is not passed to the open call.

**Status: Not fixed.** An attempt (update mode first, then read-only when `readwrite` is false) was reverted. A test showed that, with the GDAL 3.13 SQLite driver, a read-only file still opens with `GDAL_OF_UPDATE`, so the failure described above may not happen with this GDAL version, and `readwrite = true` doesn't guarantee that the file can be written. Callers also open with the default `readwrite = false` and then edit, so passing `readwrite` through as is would break them.

### 27. `vrCoordinate::ConvertToPixels` is not the inverse of `ConvertFromPixels`
**Summary:** `ConvertFromPixels` handles both signs of the extent's width and height. `ConvertToPixels` assumes positive width and negative height.
**Location:** `vrcoordinate.cpp:236-264`
It also returns `true` even when `GetPixelSize()` fails and returns `-1` (`wxNOT_FOUND`), which silently produces mirrored coordinates. `_ComputePixelSize` additionally rejects a negative width that `UpdateExtent` explicitly preserves.

**Status: Fixed.** `_ComputePixelSize` accepts a negative width and uses `fabs`. `ConvertToPixels` is the sign-aware inverse of `ConvertFromPixels`. Both return false without a pixel size.
**Tests:** `Coordinates.ConvertRoundTripAllSigns`, `ConvertToPixelsWithoutPixelSize`

---

## Low

### 28. `vrRealRect` default constructor has no effect
**Summary:** `vrRealRect(0, 0, 0, 0);` inside the constructor builds a temporary object; it does not delegate to the other constructor.
**Location:** `vrrealrect.cpp:20-22`
It works only because `wxRect2DDouble`'s default constructor already zeroes the fields. Write it as `vrRealRect() : vrRealRect(0, 0, 0, 0) {}`. Related: `IsOk()` checks only `m_width != 0`, so a rectangle with height 0 counts as valid.

**Status: Fixed.** The constructor delegates: `vrRealRect() : vrRealRect(0, 0, 0, 0) {}`. `IsOk()` is unchanged on purpose: the extent of a layer made of one horizontal line has a height of 0 and must stay valid.

### 29. `vrPerformance::_GetUsedMemory` calls `fclose(NULL)` on Linux
**Summary:** `fclose(file)` is outside the `if (file)` block.
**Location:** `vrperformance.cpp:19-26`
If `/proc/self/statm` can't be opened, this is undefined behaviour. In addition, `fscanf(...) != 0` treats `EOF` (-1) as success.

**Status: Fixed.** `fclose` is inside the `if (file)` block, and the `fscanf` result is tested with `== 1`.

### 30. `tmPercent::GetPercent` can divide by zero and overflow
**Summary:** The method divides by `m_totalValue` without checking for 0. The `(int)` cast applies to `m_actualValue` before the multiplication by 100.
**Location:** `tmpercent.cpp:60-64`
`(int)m_actualValue * 100` overflows `int` once the value exceeds about 21 million, and `Create(0)` or using the object before `Create` makes the division divide by zero.

**Status: Fixed.** `GetPercent` returns 100 when the total is 0 or less, and computes in 64 bits.
**Tests:** `Percent.ZeroTotal`, `Percent.LargeValues`

### 31. Possible divisions by zero in the colour and extent maths
**Summary:** Several formulas divide by a value that the user or the data can set to 0.
**Location:**
- `vrrendercoltop.cpp:54`: `m_colorStretchMax - m_colorStretchMin`
- `vrrendercoltop.cpp:112`: `myStretchRadius - minstretchradius`
- `vrcoordinate.cpp:159-164`: window size smaller than `vrCOORDINATE_MARGIN`
- `vroperationvectorprofiler.cpp:72-73`: pixel width or height of 0
`GetColorFromCircleCoord` also stores the radius in an `int`, so the saturation steps by whole pixels.

**Status: Fixed.** Coltop: an empty stretch (min >= max) gives no saturation (white), and the radius is a `double`. `ComputeFullExtent` returns false when the window is smaller than the margin. The profiler case was fixed by #20.
**Tests:** `Render.ColtopEmptyStretch`, `Coordinates.FullExtentWindowSmallerThanMargin`

### 32. `vrRenderRasterColtop::Serialize` is not implemented
**Summary:** It returns `false` without storing anything, so the C2D style (north angle, inversion, stretch, hemisphere) is never saved.
**Location:** `vrrendercoltop.cpp:143-145`

**Status: Fixed.** `Serialize` stores and reads the transparency, north angle, stretch, inversion and hemisphere.
**Tests:** `Serialize.RenderColtop`

### 33. Format specifiers don't match their argument types (asserts in wxWidgets debug builds)
**Summary:** Several `wxLogError` / `wxString::Format` calls pass `long`, `GIntBig` or `unsigned` arguments to `%d` / `%ld`.
**Location:**
- `vrlayervector.cpp:87`: `%d` with a `long` fid
- `vrlayervector.cpp:456`, `524`, `654`, `678`: `%ld` with `GIntBig` (`long long`)
- `vrlayervectorc2p.cpp:137`: `%ld` with `GIntBig`
- `vrrendervectorc2p.cpp:96`, `118`, `223`: `%d` with a `long`
- `vroperationvectorprofiler.cpp:159`: `%ld` with an `unsigned int`
wxWidgets checks format strings against argument types and asserts on a mismatch. On Windows, `long` is 32-bit, so the printed values can also be wrong.

**Status: Fixed.** `%lld` with a `long long` cast for `GIntBig` FIDs, `%ld` for `long` values. The profiler one was fixed by #20.

### 34. `vrViewerDisplay::OnPaint` draws the "no data" message through a `wxClientDC`
**Summary:** Inside a paint handler that already has a `wxPaintDC`, `_DrawRoundedMessage` creates a `wxClientDC` and a `wxBufferedDC`.
**Location:** `vrviewerdisplay.cpp:25-73`
Drawing through a `wxClientDC` during `EVT_PAINT` is unsupported on macOS and GTK3, so the message may not appear. Pass the `wxPaintDC` in instead. Also, `OnSizeChange` uses `&&` where `||` was probably intended (`vrviewerdisplay.cpp:89`). And `OnMouseDown` calls `CaptureMouse()` without checking `HasCapture()`, which asserts on a second mouse-down.

**Status: Fixed.** The message is drawn into the `wxPaintDC` passed to `_DrawRoundedMessage`. `OnSizeChange` uses `||`. `CaptureMouse()` is only called when the window doesn't have the capture.

### 35. `vrLayerVectorOGR::GetData` stops drawing at the first unsupported geometry
**Summary:** A single `GeometryCollection` (or any other unsupported type) makes the method return `false`, and the remaining features are not drawn.
**Location:** `vrlayervector.cpp:653-657`, `677-681`
Also, once a polygon has been drawn, `pDC` stays on `myGCDC` for all later features, so the "fast and ugly" DC choice is silently lost for mixed layers.

**Status: Fixed.** An unsupported geometry is skipped and logged once (with a count at the end), the other features are drawn and `GetData` returns true. A new `_DrawGeometry` gives the `wxGCDC` to polygons only, so the DC of the other features doesn't change.
**Tests:** `LayerVectorOGR.DrawSkipsUnsupportedGeometry`

### 36. C2P layers crash when "fast and ugly DC" is turned on
**Summary:** `vrLayerVectorC2P::_DrawPoint` / `_DrawPolygon` call `dc->GetGraphicsContext()`, which returns `nullptr` on a plain `wxMemoryDC`.
**Location:** `vrlayervectorc2p.cpp:31`, `122`; DC selection in `vrlayervector.cpp:609-612`
The C2P renders derive from `vrRenderVector`, so `IsUsingFastAndUglyDC()` applies to them. With that option on and transparency at 0, the point path receives the plain DC and dereferences a null graphics context. The polygon path only escapes because `GetData` always switches to `myGCDC` before drawing a polygon.

**Status: Fixed.** A new virtual `_NeedsGraphicsContext()` (true for C2P layers) disables the fast DC. The C2P draw methods return if the graphics context is null.
**Tests:** `RendererC2P.DrawDipsWithFastDC`

### 37. `vrSerialize` has ambiguous `operator<<` overloads, and `IsOk()` is always true
**Summary:** `operator<<(wxString)` and `operator<<(const wxString&)` both exist, so `serial << someString` does not compile. Read errors are never reported.
**Location:** `vrserialize.h:73-75`, `103-105`
`ReadInt` logs an error but returns 0. `IsOk()` always returns `true`, so `Serialize()` can never report a failure. Values that contain `|` (the separator) also corrupt the stream.

**Status: Fixed.** The `operator<<(wxString)` overload is removed. `IsOk()` returns false after a missing or invalid value. `%` and `|` are encoded as `%25` and `%7C` in strings and fonts. Note: a `Serialize()` reading a stream written with fewer fields now returns false, and an old string containing `%7C` or `%25` literally is decoded differently.
**Tests:** `Serialize.StringWithSeparator`, `Serialize.ReadErrors`

### 38. Overviews leave a global GDAL setting changed
**Summary:** `BuildOverviews` sets `USE_RRD=YES` globally and never restores it.
**Location:** `vrlayerraster.cpp:908-911`
Every later overview build in the process, including those of other layers or code, then writes `.aux` RRD files.

**Status: Fixed.** `USE_RRD` is set with `CPLSetThreadLocalConfigOption` for the call only, then the previous value is restored.
**Tests:** `RasterDrawGDAL.BuildOverviewsRestoresConfig`

### 39. Memory allocators are mixed
**Summary:** Buffers allocated with `malloc` are freed with `CPLFree`.
**Location:** `vrlayerraster.cpp:177` vs `201-204`, `219-222`, `248-251`, `276-279`, `309-312`, `356-359`, `415` vs `435-438`
This works only because `CPLFree` maps to `free` in default GDAL builds. With `VSI_DEBUG` / `DEBUG_VSIMALLOC` it corrupts the heap. Use `free` consistently, since `wxImage::SetData` takes ownership and calls `free`.

**Status: Fixed.** The image buffers are freed with `free`. `CPLMalloc` / `CPLFree` stay paired for the GDAL scan buffers.

### 40. The raster extent cache is not reset on reopen
**Summary:** `_Close()` resets the statistics but not `m_imgExtent` / `m_imgPxSize`.
**Location:** `vrlayerraster.cpp:46-60`, `510-526`
After `Open()` is called again with another file on the same object, `GetExtent()` returns the previous file's extent. `vrLayerVectorOGR::Open` similarly leaves the dataset open when layer 0 can't be read.

**Status: Fixed.** `_Close()` resets `m_imgExtent` and `m_imgPxSize`. `vrLayerVectorOGR::Open` closes the dataset when layer 0 can't be read.
**Tests:** `RasterDrawGDAL.ReopenResetsExtent`, `LayerVectorOGR.OpenWithoutLayerClosesDataset`

### 41. Teardown order and ownership are fragile
**Summary:** `vrLayerManager` deletes the layers before the viewer layer managers, and `vrViewerLayerManager` `delete`s windows it does not own.
**Location:** `vrlayermanager.cpp:31-49`, `vrviewerlayermanager.cpp:78-96`, `vrviewertoc.cpp:430`, `971`
While the viewer managers are being destroyed, renderers hold dangling `vrLayer*` pointers. `vrViewerLayerManager`'s destructor calls `delete` on the display and the TOC control (child windows of the frame). This only works if the app destroys the layer manager before wxWidgets destroys the child windows, as `vroomLoaderFrame` does. Any other order means a double delete. Using `Destroy()` and deleting the viewer managers first would be safer.

**Status: Fixed.** `vrLayerManager` deletes the viewer managers before the layers. The display detaches itself from its manager when it is destroyed (`DetachDisplay`). The parent window and the TOC controls are held by `wxWeakRef`, so a window destroyed with its parent isn't deleted again. The parent window still asserts in wxWidgets debug builds if it is destroyed first, because the manager's event handler is pushed on it: destroying the layer manager first remains the recommended order.
**Tests:** `ViewerTeardown.ParentWindowDestroyedFirst` (skipped on GTK)

### 42. The C2P label uses a magic `fid == 1` to mean "selected"
**Summary:** `vrLayerVectorC2P::_DrawPoint` passes the selection flag as the `fid` argument, and `vrLabelC2P::AddFeature` treats `fid == 1` as selected.
**Location:** `vrlayervectorc2p.cpp:112`, `vrlabelc2p.cpp:31-33`
It works today, but any caller that passes a real FID will highlight feature #1. `AddFeature` also casts `geom` to `OGRPoint*` without checking its type.

**Status: Fixed.** `vrLabel::SetFeatureSelected()` (overridden by `vrLabelC2P`) gives the selection, the real FID is passed to `AddFeature`, and `AddFeature` refuses a geometry that isn't a point.
**Tests:** `C2PDipText.SelectionIsNotTheFid`

---

## Found while fixing

### 43. C2P dips at 0, 90, 180 or 270 degrees are not drawn on macOS
**Summary:** `wxGraphicsPath::GetBox()` returns an empty box for a path made of one horizontal or vertical segment, so the dip is considered outside the window.
**Location:** `vrlayervectorc2p.cpp`, `_DrawPoint`
On macOS the box of each dip path (one segment) is (0, 0, 0, 0) when the segment is horizontal or vertical. Both boxes are empty for an axis-aligned dip, the intersection test with the window fails, and the dip is skipped.

**Status: Fixed.** The dip box is computed from the four segment ends, rotated and translated, then compared with the window size.
**Tests:** `RendererC2P.DrawDipsWithFastDC` (draws both dips, with and without the fast DC)

### 44. Tests sharing output files fail when ctest runs them in parallel
**Summary:** `gtest_discover_tests` runs each test in its own process, and ctest runs them in parallel. Tests of the same fixture wrote, overwrote and deleted the same files in `output_test_data`.
**Location:** `test/src` fixtures `PixelValueGDAL`, `RasterDrawGDAL`, `RendererC2P`, `ViewerTOCTree`
The failures were random (SQLite "disk I/O error", shapefile creation errors), and every test passed on its own or with `ctest -j1`.

**Status: Fixed.** `GetTestOutputDir()` (in `test_param.h.in`) gives each test its own directory, `output_test_data/<Suite>.<Test>/`, and the fixtures that write files use it.

---

## Remaining work
1. **#26**: decide what `readwrite = false` should mean for C2P projects, and check how the GDAL SQLite driver handles a read-only file opened with `GDAL_OF_UPDATE`.
2. **Linux CI**: the `ViewerTOCTree.*` and `ViewerTeardown.*` tests are skipped on GTK, because the test program doesn't initialise GTK. Initialising it (for example with `gtk_init_check`, as hinted in `test_setup.cpp`) would let CI run them under `xvfb-run`.
3. **No automated test** for #11, #14, #18, #24, #28, #29, #33, #34 and #39: these need a display, a failing GDAL read, a debug build or a leak checker. Running the tests under AddressSanitizer / LeakSanitizer would cover the memory-related ones.
