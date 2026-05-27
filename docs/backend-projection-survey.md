# Backend Survey: Projection Image Placement and Corner Pinning

**Date:** 2026-05-26  
**Branch:** `feat/mapping-update`  
**Survey scope:** projection calibration ownership, persistence, WebSocket protocol, mask metadata, threading, and recommended contract for the image-placement + corner-pinning feature.

---

## 1. Files and Classes That Own Projection Calibration State

There are **two separate calibration objects** in the codebase. This is the most important structural fact.

### `ProjectionMapper` — the live, interactive warp (`src/ProjectionMapper.h/.cpp`)

This is the authoritative projection object for the web-facing feature. It:

- Stores four normalized `[0, 1]` corners in `std::array<glm::vec2, 4> cornersNorm`.
- Builds and maintains a 16 × 16 subdivided warp-grid mesh (`ofMesh warpGridMesh_`) used at draw time.
- Owns keyboard (`keyPressed`), mouse (`mousePressed/Dragged/Released`), and save/load operations.
- Exposes `setCornerNormalized(index, x, y)` and `setAllCornersNormalized(corners)` for programmatic mutation.
- Is the object `WebControlServer` holds a pointer to (`ProjectionMapper * projectionMapper_`).
- Persists to/from `projection_calibration.json` (relative to `bin/data/`).
- Tracks a `cornersDirty_` flag the web server polls to include in `projectionChanged` broadcasts.
- Is set up and wired in `ofApp::setup()`:

```cpp
projectionMapper.setup(static_cast<float>(ofGetWidth()), static_cast<float>(ofGetHeight()));
projectionMapper.load("projection_calibration.json");
```

### `CalibrationMapper` — the legacy overlay quad (`src/Calibration/CalibrationMapper.h/.cpp`)

This is an older, read-only overlay object. It:

- Also stores four normalized corners in `std::array<glm::vec2, 4> cornersNorm`.
- Has no web exposure — never touched by `WebControlServer`.
- Has no interactive editing — no mouse/keyboard handling, no warp mesh.
- Persists to/from `calibration.json` via `AppConfig::calibrationFilePath()` (a separate file from `ProjectionMapper`'s).
- Is only used by `WaterRenderer::drawScene()` to draw a passive alignment overlay when `layersShowCalibration` is true.
- `ofApp::reloadAssets()` calls `calibration.reload()` on startup and shift-R.

**Only `ProjectionMapper` is relevant to the new feature. `CalibrationMapper` is a legacy overlay and should not be extended.**

---

## 2. Persistence Format and Location

### `ProjectionMapper` — `bin/data/projection_calibration.json`

Current format (version 1):

```json
{
  "version": 1,
  "corners": [
    { "x": 0.0, "y": 0.0 },
    { "x": 1.0, "y": 0.0 },
    { "x": 1.0, "y": 1.0 },
    { "x": 0.0, "y": 1.0 }
  ]
}
```

Order is: `[0] = TL, [1] = TR, [2] = BR, [3] = BL`.

- Written by `ProjectionMapper::save(path)` via `ofSavePrettyJson`.
- Read by `ProjectionMapper::load(path)`.
- Triggered from web via `saveProjection` message → `handleSaveProjection` → `projectionMapper_->save("projection_calibration.json")`.
- Triggered from keyboard via `s` key.
- File does **not** record output dimensions, mask metadata, or placement transforms.

### `CalibrationMapper` — `bin/data/calibration.json`

Same format (version 1, corners array). Separate file. Managed independently. Not web-exposed.

---

## 3. Current WebSocket Messages Related to Projection Calibration

All projection messages are handled in `WebControlServer::handleClientMessage()` and routed to dedicated handlers. All handlers run on the **main openFrameworks thread** (drained from `pendingInbound_` in `update()`).

### Client → Server

#### `setProjectionCorner`
Set a single corner by name.

```json
{
  "type": "setProjectionCorner",
  "requestId": "optional-string",
  "corner": "topLeft",
  "point": { "x": 0.05, "y": 0.03 }
}
```

- `corner` accepts: `"topLeft"`, `"topRight"`, `"bottomRight"`, `"bottomLeft"`.
- `point.x` and `point.y` are **normalized [0, 1]** coordinates.
- Coordinates are **clamped to [0, 1]** inside `setCornerNormalized`.
- Calls `broadcastProjectionChanged()` after applying.

#### `setProjectionCorners`
Set all four corners atomically.

```json
{
  "type": "setProjectionCorners",
  "requestId": "optional-string",
  "corners": {
    "topLeft":     { "x": 0.0, "y": 0.0 },
    "topRight":    { "x": 1.0, "y": 0.0 },
    "bottomRight": { "x": 1.0, "y": 1.0 },
    "bottomLeft":  { "x": 0.0, "y": 1.0 }
  }
}
```

- All four corners required. Coordinates clamped to [0, 1].

#### `saveProjection`
Persist current corners to disk.

```json
{ "type": "saveProjection", "requestId": "optional-string" }
```

- Writes `projection_calibration.json`.
- Does **not** save placement or mask context (none exist yet).

#### `resetProjection`
Reset corners to full-window identity quad.

```json
{ "type": "resetProjection", "requestId": "optional-string" }
```

#### `setProjectionCalibration`
Toggle or set the on-screen calibration overlay mode.

```json
{ "type": "setProjectionCalibration", "requestId": "...", "enabled": true }
```

#### `setProjectionGrid`
Enable/disable the test alignment grid.

```json
{ "type": "setProjectionGrid", "requestId": "...", "enabled": true, "gridSize": 50 }
```

### Server → Client

#### `projectionChanged` (broadcast)
Sent after any projection mutation or `saveProjection`. Also sent to each new client during the welcome handshake as a separate message immediately after `fullState`.

```json
{
  "type": "projectionChanged",
  "projection": {
    "corners": {
      "topLeft":     { "x": 0.0, "y": 0.0 },
      "topRight":    { "x": 1.0, "y": 0.0 },
      "bottomRight": { "x": 1.0, "y": 1.0 },
      "bottomLeft":  { "x": 0.0, "y": 1.0 }
    },
    "calibrationEnabled": false,
    "testGridEnabled": false,
    "gridSize": 50,
    "dirty": false
  }
}
```

#### `ack`
Sent for any message with a `requestId`.

```json
{ "type": "ack", "requestId": "...", "ok": true }
```

---

## 4. Whether `paramSchema`, `fullState`, or Another Message Includes Projection State

### `fullState` — **YES, includes projection**

`buildFullStateMessage()` includes a `"projection"` key at the top level:

```json
{
  "type": "fullState",
  "values": { ... },
  "projection": {
    "corners": { ... },
    "calibrationEnabled": false,
    "testGridEnabled": false,
    "gridSize": 50,
    "dirty": false
  },
  "preset": "...",
  "presets": [...],
  "activeMaskId": "default"
}
```

### `paramSchema` — **NO projection corners**

`buildParamSchemaMessage(bindings_)` is built from `WebParamBinding` entries only. Projection corners are not bindings; they are not in `paramSchema`.

### On connect sequence

`sendSchemaAndState()` sends three messages in order to each new client:
1. `paramSchema` (parameter types/ranges/metadata)
2. `fullState` (current values + projection + preset + activeMaskId)
3. A standalone `{ "type": "projectionChanged", "projection": ... }` message

The `projection` key is therefore delivered **twice** on connect (once in `fullState`, once as `projectionChanged`). This is by design for clients that only listen to `projectionChanged`.

---

## 5. Coordinate System for Projection Corners

**Normalized [0, 1] relative to the output window.** This is the canonical coordinate system at every layer:

| Layer | Coordinate system |
|---|---|
| `ProjectionMapper` internal storage | Normalized [0, 1] (output window) |
| `ProjectionMapper::save/load` JSON | Normalized [0, 1] |
| `WebControlServer` inbound/outbound | Normalized [0, 1] |
| `setProjectionCorner` / `setProjectionCorners` | Normalized [0, 1] (clamped) |
| `projectionChanged` broadcast | Normalized [0, 1] |
| Mouse drag interaction (internal only) | Window pixels, divided by `windowW_/H_` immediately |
| Mesh vertices at draw time | Window pixels (computed from normalized × windowW/H) |

**Key constraint:** `setCornerNormalized` currently clamps x and y to `[0.0, 1.0]`:

```cpp
cornersNorm[...] = {glm::clamp(x, 0.f, 1.f), glm::clamp(y, 0.f, 1.f)};
```

This means off-canvas corners (e.g. `x = -0.05`) are **silently clamped to the boundary**. Supporting off-canvas pinning will require removing this clamp.

Coordinates are **not** relative to mask image pixels. There is no coordinate system today that is relative to mask natural dimensions.

---

## 6. Display/Output Dimensions

### macOS dev

The window is created at 1920 × 1080 in fullscreen mode (`ofGLFWWindowSettings` in `main.cpp`):

```cpp
settings.setSize(1920, 1080);
settings.windowMode = OF_FULLSCREEN;
```

The actual output size is the OS window size, which `ofGetWidth()` / `ofGetHeight()` report at runtime. On macOS with a Retina display, `ofGetWidth()` returns logical pixels (not physical); the GL framebuffer may be 2×.

### Rock Pi / Projector target

No platform-specific configuration exists in the codebase. The same `main.cpp` binary runs on both platforms. `OF_FULLSCREEN` will fill the connected display. Output dimensions will equal whatever the display/projector reports to the OS.

### `finalSceneFbo`

The scene is rendered into an FBO that is resized to match the window on startup and on every window-resize event:

```cpp
resizeFinalSceneFbo(ofGetWidth(), ofGetHeight());
```

`ProjectionMapper::onWindowResize` is called alongside FBO resize, so the warp mesh stays consistent with the actual output.

### Frontend query

The frontend **cannot currently query output dimensions** over the web API. `fullState` does not include `outputWidth`/`outputHeight`. The frontend has no way to know the native window size.

---

## 7. Active Mask Image Metadata Available to the Frontend

### What is currently exposed

`fullState` includes:

```json
{ "activeMaskId": "default" }
```

After a mask change, a `maskChanged` broadcast is sent:

```json
{
  "type": "maskChanged",
  "maskVersion": 3,
  "activeMaskId": "filename.png"
}
```

The mask library endpoint `GET /api/masks` returns:

```json
{
  "ok": true,
  "active": "default",
  "masks": [
    {
      "id": "default",
      "name": "fireplace_mask.png",
      "imageUrl": "/api/masks/default/image",
      "thumbUrl": "/api/masks/default/thumb",
      "source": "default",
      "deletable": false,
      "active": true
    }
  ]
}
```

### What is NOT currently exposed

| Field | Available to frontend |
|---|---|
| Mask natural pixel width | ❌ No |
| Mask natural pixel height | ❌ No |
| Mask version / timestamp for cache invalidation | ✅ `maskVersion` in `maskChanged` (integer counter only) |
| Mask URL for frontend to decode dimensions | ✅ `/api/masks/{id}/image` (frontend can fetch and decode) |
| Output window dimensions | ❌ No |

`ImageMapProcessor` has `imagePixelSize()` which returns `glm::ivec2`, but this is never sent to the frontend.

The frontend can derive mask natural dimensions by fetching `/api/masks/{id}/image` and reading the decoded image's `naturalWidth` / `naturalHeight` in the browser. But this is round-trip and fragile. It is not part of a defined contract.

### Calibration is currently global (not per-mask)

There is one `ProjectionMapper` instance and one `projection_calibration.json`. There is no per-mask calibration state anywhere in the backend.

---

## 8. Global vs Per-Mask Calibration

**Currently global.** The same four corners apply regardless of which mask is active. `ProjectionMapper` has no concept of a mask ID.

`CalibrationMapper` is also global. `calibration.json` has no mask identifier.

There is no migration path or per-mask table in any persistence layer today.

---

## 9. Threading: CivetWeb Worker Threads vs. Main Thread

### CivetWeb worker threads

These callbacks run on CivetWeb's internal thread pool (4 threads as configured):

| Callback | Thread |
|---|---|
| `onWsReady` | Worker — adds conn to `wsClients_`, enqueues to `pendingWelcome_` |
| `onWsData` | Worker — enqueues raw JSON frame to `pendingInbound_` |
| `onWsClose` | Worker — removes conn from `wsClients_` |
| `onMaskUpload` | Worker — writes file, sets `pendingMaskReload_` under mutex |
| `onMaskImage` | Worker — reads file and streams it directly (safe: read-only) |
| `onMaskLibraryApi` | Worker — file I/O only; activate sets `pendingMaskReload_` under mutex |
| `onSpawnConfigsApi` | Worker — file I/O; activate sets `pendingSpawnActivate_` under mutex |

**None of the worker-thread callbacks touch `ProjectionMapper`, `ControlRouter`, or any simulation state directly.**

### Main openFrameworks thread

These run on the main thread each frame via `webControl_.update()`:

| Operation | Where |
|---|---|
| `processPendingWelcomes()` | Sends `paramSchema`, `fullState`, `projectionChanged` to new clients |
| `processQueuedMessages()` | Parses and dispatches all inbound WebSocket frames |
| All `handle*` methods (including projection handlers) | Main thread, inside `processQueuedMessages()` |
| Mask reload callback | Main thread, inside `update()` after draining `pendingMaskReload_` |
| Spawn config activate callback | Main thread, inside `update()` |
| `emitParamChangedForChangedRouterKeys` | Main thread, called before `update()` in `ofApp::update()` |

### Projection mutations

All projection mutations (`setCornerNormalized`, `setAllCornersNormalized`, `toggleCalibrationMode`, `setTestGrid`, `resetCornersNormalized`) already execute on the main thread. There is no threading risk in the current projection path.

---

## 10. Where Calibration Updates Should Be Enqueued and Applied Safely

The existing inbound-message queue is the correct and sufficient mechanism. The current flow is:

```
CivetWeb worker thread
  → onWsData()
    → enqueueMessage() [mutex-locked push to pendingInbound_]

Main thread (ofApp::update)
  → webControl_.update()
    → processQueuedMessages()
      → handleClientMessage()
        → handleSetProjectionCorner() / handleSetProjectionCorners() / etc.
          → projectionMapper_->setCornerNormalized(...)   ← SAFE: main thread
          → broadcastProjectionChanged()                  ← SAFE: main thread
```

Any new projection state (placement transform, mask metadata, per-mask storage) must follow the same pattern:

1. Worker thread: enqueue only. No direct mutation.
2. Main thread (`processQueuedMessages`): parse, validate, apply.
3. If a new "side effect" requires main-thread execution outside the WS message path (e.g. loading a mask-specific calibration from disk when the active mask changes), use the existing `pendingMaskReload_` / callback pattern — add a new mutex-protected flag and drain it in `update()`.

---

## 11. Whether Saving Calibration Can Block the Render Loop

**Yes, briefly.** `ofSavePrettyJson` is a synchronous disk write. For a small JSON file (< 1 KB), this is sub-millisecond on both macOS and Rock Pi under normal conditions. It is not a practical concern.

However, `handleSaveProjection` is called on the **main thread** (inside `processQueuedMessages`). The disk write happens inline with the frame loop. If the file system is slow (e.g. SD card on Rock Pi under load), this could cause a frame stall.

**Recommendation for new feature:** Do not change this behavior initially. If placement data grows larger, move the save to a dedicated background thread with a completion callback that sends the `ack`. But for the initial implementation, synchronous save is acceptable and consistent with all other persistence in the codebase (`CalibrationMapper::save`, preset saves).

---

## 12. Current Compatibility Expectations with Existing Frontend

The existing frontend consumes:

- `paramSchema` message on connect for parameter UI.
- `fullState` on connect for initial values (including `projection.corners`, `activeMaskId`, `preset`).
- `projectionChanged` for corner updates (both on connect and on change).
- `setProjectionCorner` / `setProjectionCorners` / `saveProjection` / `resetProjection` for sending updates.
- `setProjectionCalibration` / `setProjectionGrid` for calibration overlay controls.

**Backwards-compatibility constraints:**

- `projection.corners` shape in `projectionChanged` and `fullState` must remain an object with `topLeft/topRight/bottomRight/bottomLeft` keys, each `{x, y}`.
- Coordinates in those fields must remain normalized [0, 1].
- `setProjectionCorner` and `setProjectionCorners` must continue to be accepted with their current shape.
- New fields must be additive only — no removal or renaming of existing keys.

---

## 13. Recommended Backend Contract for the New Feature

The new feature requires:

1. **Independent output dimensions** — frontend needs to know the window size to interpret placement transforms correctly.
2. **Independent mask image dimensions** — frontend needs natural image size to position handles at image corners.
3. **Image placement transform** — translate, scale, rotation applied to the mask image before corner pinning.
4. **Whole-image scale** — a uniform scale factor as part of the placement transform.
5. **Four draggable image corners** — corners expressed in mask-image pixels, possibly off-canvas.
6. **Off-canvas coordinates** — corners must be allowed to go outside [0, 1] normalized space.
7. **Persistence across restart.**

### Recommended persisted shape (version 2)

```json
{
  "version": 2,
  "outputSize": { "width": 1920, "height": 1080 },
  "maskImage": {
    "id": "default",
    "width": 800,
    "height": 600
  },
  "placement": {
    "x": 0.0,
    "y": 0.0,
    "scaleX": 1.0,
    "scaleY": 1.0,
    "rotation": 0.0
  },
  "corners": {
    "topLeft":     { "x": 0.0,   "y": 0.0 },
    "topRight":    { "x": 800.0, "y": 0.0 },
    "bottomRight": { "x": 800.0, "y": 600.0 },
    "bottomLeft":  { "x": 0.0,   "y": 600.0 }
  }
}
```

**Coordinate basis for `corners`:** mask image pixels (natural dimensions). This makes corner positions independent of both output resolution and placement scale, and means the identity quad is always `{(0,0), (W,0), (W,H), (0,H)}` for mask of size W × H.

**`placement`:** x/y in output pixels, scaleX/Y dimensionless, rotation in degrees. This decouples the overall position/size of the mask image on the output from the corner deformation.

**`outputSize`:** stored at save time for debugging and migration. Not used as a constraint at load time — the projection warp adapts to the current window.

**`maskImage`:** stored at save time. Backend should warn but not reject if the loaded calibration's `maskImage.id` differs from the current active mask (it's a hint for the frontend, not a hard association).

### Recommended WebSocket additions

#### New server-to-client fields in `projectionChanged` and `fullState.projection`

Add to the `projection` object (additive only):

```json
{
  "corners": { ... },
  "placement": {
    "x": 0.0, "y": 0.0,
    "scaleX": 1.0, "scaleY": 1.0,
    "rotation": 0.0
  },
  "outputSize": { "width": 1920, "height": 1080 },
  "maskImage": { "id": "default", "width": 800, "height": 600 },
  "calibrationEnabled": false,
  "testGridEnabled": false,
  "gridSize": 50,
  "dirty": false
}
```

`corners` coordinates change meaning: they move from normalized [0,1] output-space to **mask-image pixels** (off-canvas allowed). This is a **breaking change** to the `corners` field. To remain backwards-compatible, either:

- Rename the new corners to `imageCorners` and keep the existing `corners` as normalized output-space (dual representation), or
- Bump the protocol version and document the migration.

**Recommendation:** use `imageCorners` for the new per-image-pixel corners, and deprecate (but keep) `corners` as normalized output-space until the frontend is fully migrated. The backend can compute both from the same internal state.

#### New client-to-server messages

```json
{
  "type": "setProjectionPlacement",
  "requestId": "...",
  "placement": {
    "x": 100.0, "y": 50.0,
    "scaleX": 1.2, "scaleY": 1.2,
    "rotation": 0.0
  }
}
```

```json
{
  "type": "setProjectionImageCorner",
  "requestId": "...",
  "corner": "topLeft",
  "point": { "x": -20.0, "y": -15.0 }
}
```

```json
{
  "type": "setProjectionImageCorners",
  "requestId": "...",
  "corners": {
    "topLeft":     { "x": -20.0, "y": -15.0 },
    "topRight":    { "x": 820.0, "y": -15.0 },
    "bottomRight": { "x": 820.0, "y": 615.0 },
    "bottomLeft":  { "x": -20.0, "y": 615.0 }
  }
}
```

All of these follow the existing enqueue-on-worker / apply-on-main pattern with no protocol changes to the threading model.

#### Mask dimension injection into `projectionChanged`

When the active mask changes, `maskChanged` broadcast should include mask natural dimensions:

```json
{
  "type": "maskChanged",
  "maskVersion": 4,
  "activeMaskId": "my-tile.png",
  "maskWidth": 1024,
  "maskHeight": 768
}
```

`ImageMapProcessor::imagePixelSize()` already returns this on the main thread.

#### Off-canvas clamp removal

`ProjectionMapper::setCornerNormalized` currently clamps to [0, 1]. For `setProjectionImageCorner`, the new handler should **not** clamp. The off-canvas range must be allowed. The existing `setProjectionCorner` / `setProjectionCorners` handlers can retain clamping for backwards compatibility.

---

## 14. Files Likely to Change

| File | Why |
|---|---|
| `src/ProjectionMapper.h/.cpp` | Add `placement` struct; add `imageCorners`; remove clamp from new setter; update `save/load` for version 2; expose `getOutputSize()` |
| `src/WebControl/WebControlServer.h/.cpp` | Add `handleSetProjectionPlacement`, `handleSetProjectionImageCorner(s)`; update `buildProjectionJson()` to include `outputSize`, `maskImage`, `placement`, `imageCorners`; pass `ImageMapProcessor*` or mask size to `buildProjectionJson` |
| `src/ofApp.h/.cpp` | Pass mask image size into `buildProjectionJson` (or via a callback); wire new projection handlers |
| `src/ImageMaps/ImageMapProcessor.h/.cpp` | Already has `imagePixelSize()` — no change needed unless additional metadata fields are required |
| `bin/data/projection_calibration.json` | Format upgrade (version 1 → version 2); needs migration fallback in `load()` |
| `src/WebControl/README.md` | Update protocol table |
| `src/ProjectionMapper.h` — `setCornerNormalized` | Remove clamp or add unclamped overload for image-space corners |

**Files unlikely to change:**
- `src/Calibration/CalibrationMapper.h/.cpp` — separate legacy overlay, not part of this feature.
- `src/WebControl/WebParamBindings.cpp` — projection is not a `WebParamBinding`.
- `src/Core/AppConfig.h/.cpp` — `calibrationFilePath()` returns `"calibration.json"` (legacy); `ProjectionMapper` hardcodes `"projection_calibration.json"` — consider adding a constant to `AppConfig` for consistency, but not required.

---

## 15. Risks and Unanswered Questions

### Confirmed risks

1. **`corners` coordinate system breaking change.** Moving from normalized output-space to mask-image pixels is a semantic break on an existing field. Any frontend that already interprets `corners` as normalized [0, 1] will break unless the field is aliased or versioned. The safest path is to add `imageCorners` alongside `corners` (keep both).

2. **`setCornerNormalized` clamping.** Off-canvas placement requires removing the clamp. The existing `setProjectionCorner` / `setProjectionCorners` WS handlers call into this same method. Two options: (a) remove the clamp globally and accept that existing messages also allow off-canvas, (b) add a new unclamped internal path and keep the old clamped path for the legacy messages. Option (a) is simpler and probably correct.

3. **No output size in the web API.** The frontend has no way to know the actual window size. Without this, it cannot correctly map normalized projection corners back to screen positions. `outputSize` must be added to `buildProjectionJson()` and populated from `projectionMapper_->windowW_` and `projectionMapper_->windowH_` (currently private — needs getter or friend access).

4. **Mask natural size not delivered on connect.** `maskImage.width/height` needs to flow into `fullState` and `projectionChanged` on the welcome sequence. The backend needs a way to get the current active mask size, either by holding a pointer to `ImageMapProcessor` in `WebControlServer`, or by having `ofApp` call a setter whenever the mask changes.

5. **Per-mask calibration is global today.** If the design requires per-mask calibration, the persistence layer (`projection_calibration.json`) needs to become a dictionary keyed by mask ID, or a directory of per-mask files. This is a significant schema change. The survey recommends: store the `maskImage.id` at save time as a hint, but keep calibration global initially. Per-mask can be layered later.

6. **Placement transform is not yet computed into the warp mesh.** `ProjectionMapper::updateWarpGridVertices` currently maps corners directly from normalized [0, 1] window space. Once corners are in mask-image space, the render path must transform them: apply placement (translation + scale + rotation), normalize to output pixels, then pass to the warp grid. This is a non-trivial change to the draw path.

7. **Rock Pi SD card write latency.** Synchronous JSON save on the main thread is acceptable for the current < 1 KB file. The new format is still small; no risk unless binary blobs are added.

### Unanswered questions

- **Does the Rock Pi projector output at 1920 × 1080 always, or can it vary?** If variable, `outputSize` in the persisted file must never be used as a constraint — only as a diagnostic snapshot.
- **Should placement be stored in output pixels or normalized output coordinates?** Output pixels are more intuitive for the frontend but make the file less resolution-portable. Normalized output coordinates are more portable but require the frontend to know output size to display meaningful handles.
- **Should rotation in `placement` be degrees or radians?** Degrees are more frontend-friendly. Recommend degrees in the JSON and API.
- **Is the warp-grid approach (`ProjectionMapper`) sufficient for the combined placement + corner pinning, or does the render pipeline need a separate "mask placement" pre-pass before the corner warp?** If placement is computed as a transform into the corner positions before the warp, no separate pass is needed. This must be confirmed with the render team.
- **Will `CalibrationMapper` and `calibration.json` be deprecated?** They are currently only used for the water-mode debug overlay. They are harmless but confusing given the parallel system.

---

## Summary: Smallest Safe Backend Contract

The minimum backend changes needed to unblock the frontend, in order of priority:

1. **Add `outputSize` to `buildProjectionJson()`** — expose `windowW_`/`windowH_` (add getter to `ProjectionMapper`). Zero risk, additive only.

2. **Add `maskImage` (id, width, height) to `buildProjectionJson()`** — wire `ImageMapProcessor*` into `WebControlServer` (or add a setter for current mask size). Update `maskChanged` broadcast to include `maskWidth`/`maskHeight`. Additive only.

3. **Add `imageCorners` to `buildProjectionJson()`** — new field, mask-image-pixel coordinates. Keep existing `corners` (normalized) unchanged. Additive only.

4. **Add `handleSetProjectionImageCorners()`** — new WS message type `setProjectionImageCorners`, unclamped setter path. Additive only.

5. **Add `placement` struct to `ProjectionMapper`** and expose via `buildProjectionJson()`. Add `handleSetProjectionPlacement()`. Additive only.

6. **Update `ProjectionMapper::save/load`** to version 2 with `placement`, `imageCorners`, `outputSize`, `maskImage`. Include fallback for version 1 files (identity placement, corners from existing normalized corners converted to image-pixel space using stored mask size).

7. **Update warp mesh computation** to apply placement transform + image-pixel corners → screen pixels. This is the only non-additive render change and should be done last, after the data model is stable.

The frontend should not implement any coordinate transforms or default behaviors that are not explicitly specified in this contract. The backend is the source of truth for coordinate space definitions and migration defaults.