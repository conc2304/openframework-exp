# WebControl

## Overview

`WebControl` embeds an HTTP + WebSocket server (via [CivetWeb](https://github.com/civetweb/civetweb)) directly into the openFrameworks app, exposing all simulation parameters and assets to browser-based UIs. It serves a static SPA from `bin/data/web/` and keeps browser clients in sync with the C++ parameter state via a JSON WebSocket protocol. All CivetWeb callbacks are thread-safe by design: they enqueue work into mutex-protected queues, and the openFrameworks main thread drains them on each `update()` tick.

---

## Files

- **`WebControlServer.h`** — Declaration of `WebControlServer`; defines the public API, callback registrations, and all internal queue/mutex state.
- **`WebControlServer.cpp`** — Implementation: CivetWeb lifecycle, WebSocket protocol dispatch, HTTP REST handlers for masks and spawn configs, projection and preset handlers, and the main-thread `update()` pump.
- **`WebParamBindings.h`** — Declares `WebParamBinding` (the per-parameter descriptor struct), `WebParamType` enum, experience-mode name helpers, and the factory function `makeMvpWebBindings`.
- **`WebParamBindings.cpp`** — Builds the full binding table for every controllable parameter (water physics, fire, tron, pacman, ant, ink, rendering, color system, gradients), generates JSON schema messages and the UI settings manifest.

---

## Key Concepts

### `WebParamBinding`
The central data structure. Each instance maps a stable public API identifier (e.g. `"water.gravity"`) to a `ControlRouter` key, carries a JSON `schema` (type, min/max/step, group, mode visibility) and an optional `uiManifest` (drawer placement, category ordering, dependency rules for the SPA), plus `apply` and `read` function objects. Gradient bindings bypass `ControlRouter` and read/write `ControlPanel` fields directly.

### Thread-Safety Model
CivetWeb runs its own worker thread pool. Handlers must never mutate `ControlRouter` or `ProjectionMapper` directly. Three mutex-protected queues bridge the threads:
- `pendingWelcome_` — new WebSocket connections awaiting their initial schema+state push.
- `pendingInbound_` — inbound WebSocket frames awaiting dispatch on the main thread.
- `pendingMaskReload_` / `pendingSpawnActivate_` — HTTP-triggered side effects that must execute on the main thread.

`update()` drains all queues and fires any pending callbacks every frame.

### WebSocket Protocol (version 2)
Messages are JSON objects with a `"type"` discriminator. Key types:

| Direction | Type | Purpose |
|---|---|---|
| Server → Client | `paramSchema` | Full parameter schema + current values on connect |
| Server → Client | `fullState` | All current values, v2 projection object, preset, mask state |
| Server → Client | `paramChanged` | Single parameter change notification |
| Server → Client | `projectionChanged` | Full v2 projection object broadcast |
| Server → Client | `presetLoaded`, `maskChanged`, `simulationReset` | Event broadcasts |
| Client → Server | `setParam` | Set a single parameter by public ID |
| Client → Server | `patchSettings` | Batched multi-parameter update with validation |
| Client → Server | `setProjectionCorner` | Set one image-space corner (no clamp) |
| Client → Server | `setProjectionCorners` | Set all four image-space corners atomically |
| Client → Server | `setProjectionPlacement` | Set whole-image translation/scale/rotation |
| Client → Server | `saveProjection` | Persist current projection state to disk |
| Client → Server | `resetProjection` | Reset to defaults for active mask dimensions |
| Client → Server | `setProjectionCalibration` | Toggle calibration overlay mode |
| Client → Server | `setProjectionGrid` | Enable/disable test alignment grid |
| Client → Server | `getPresets`, `loadPreset` | Preset management |
| Client → Server | `resetSimulation`, `setMode` | Simulation lifecycle |

Responses use an `"ack"` message with `requestId` echo for reliable request/response pairing.

---

## Version 2 Projection Contract

The projection state object included in `fullState.projection` and `projectionChanged.projection`:

```json
{
  "version": 2,
  "outputSize": { "width": 1920, "height": 1080 },
  "maskImage":  { "id": "default", "width": 800, "height": 600 },
  "placement":  { "x": 0, "y": 0, "scaleX": 1, "scaleY": 1, "rotation": 0 },
  "corners": {
    "topLeft":     { "x": 0,   "y": 0 },
    "topRight":    { "x": 800, "y": 0 },
    "bottomRight": { "x": 800, "y": 600 },
    "bottomLeft":  { "x": 0,   "y": 600 }
  },
  "calibrationEnabled": false,
  "testGridEnabled":    false,
  "gridSize":           50,
  "dirty":              false
}
```

**Coordinate rules:**
- `outputSize` — current `ofGetWidth()` / `ofGetHeight()` in logical pixels.
- `maskImage.width/height` — natural pixel dimensions of the active mask image.
- `placement.x/y` — whole-image translation in output/display pixel coordinates (off-canvas valid).
- `placement.scaleX/Y` — dimensionless; must be positive.
- `placement.rotation` — degrees (stored and persisted; render pass currently uses scale+translate only).
- `corners.*` — corner-pin points in mask image natural pixel coordinates (off-image and off-canvas values allowed; never clamped).

**`maskChanged` broadcast includes dimensions:**
```json
{
  "type": "maskChanged",
  "maskVersion": 4,
  "activeMaskId": "uploaded-mask.png",
  "maskWidth": 1024,
  "maskHeight": 768
}
```

---

## HTTP REST Endpoints
- `POST /api/mask/upload` — upload PNG/JPEG/WebP mask (multipart or raw body, max 10 MB).
- `GET /api/mask/current.png` — serve the currently active mask file.
- `GET|POST|DELETE /api/masks/**` — mask library CRUD: list, upload, activate, delete.
- `GET|POST|DELETE /api/spawn-configs/{maskId}/**` — spawn-region config CRUD per mask; `POST /{maskId}/{configId}/activate` enqueues activation to the main thread.
- All endpoints emit `Access-Control-Allow-Origin: *` CORS headers; `OPTIONS` preflight is handled everywhere.
- Extensionless URIs fall back to `index.html` for SPA client-side routing.

---

## Integration

`WebControlServer` is owned by `ofApp` as `webControl_` and wired up in `ofApp::setup()`:

```cpp
webControl_.setup(&controlRouter, &projectionMapper, &presets,
                  &spawnConfigManager_, 8080, &gui);
webControl_.setOnSimulationReset([this]() { restartSimulation(); });
webControl_.setOnMaskReload([this](const std::string & absPath) { ... });
webControl_.setOnSpawnConfigActivate([this](...) { onSpawnConfigActivate(...); });
```

After every mask reload/activation, `ofApp::reloadAssets()` calls:
```cpp
webControl_.setActiveMaskInfo(maskId, maskWidth, maskHeight);
```
This updates the cached dimensions used in `projectionChanged` and `maskChanged` broadcasts.

Each frame in `ofApp::update()`:
1. `webControl_.emitParamChangedForChangedRouterKeys(controlRouter)` — scans `ControlRouter`'s dirty flags and broadcasts any changed parameters.
2. `webControl_.update()` — drains the inbound/welcome queues and fires mask/spawn callbacks.

**Upstream dependencies:**
- `Controls/ControlRouter` — authoritative parameter store.
- `Controls/ControlPanel` — gradient field storage.
- `Controls/PresetManager` — preset listing and loading.
- `ProjectionMapper` — v2 placement + image-space corners + output size.
- `SpawnConfig/SpawnConfigManager` — per-mask spawn region configs.

**Downstream consumers:**
- Browser SPA at `bin/data/web/` connects to `ws://localhost:8080/ws`.
- `ofApp` listens to three callback hooks for main-thread side effects.
