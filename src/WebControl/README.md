# WebControl

## Overview

`WebControl` embeds an HTTP + WebSocket server (via [CivetWeb](https://github.com/civetweb/civetweb)) directly into the openFrameworks app, exposing all simulation parameters and assets to browser-based UIs. It serves a static SPA from `bin/data/web/` and keeps browser clients in sync with the C++ parameter state via a JSON WebSocket protocol. All CivetWeb callbacks are thread-safe by design: they enqueue work into mutex-protected queues, and the openFrameworks main thread drains them on each `update()` tick.

---

## Files

- **`WebControlServer.h`** — Declaration of `WebControlServer`; defines the public API, callback registrations, and all internal queue/mutex state.
- **`WebControlServer.cpp`** — Implementation: CivetWeb lifecycle, WebSocket protocol dispatch, HTTP REST handlers for masks and spawn configs, projection and preset handlers, and the main-thread `update()` pump.
- **`WebParamBindings.h`** — Declares `WebParamBinding` (the per-parameter descriptor struct), `WebParamType` enum, experience-mode name helpers, and the factory function `makeMvpWebBindings`.
- **`WebParamBindings.cpp`** — Builds the full binding table for every controllable parameter (water physics, fire, tron, pacman, ant, ink, rendering, color system, gradients), generates JSON schema messages and the UI settings manifest. Water controls are organized into seven user-intent categories (Source, Motion, Appearance, Surface + Trails, Pool + Flow Field, Pooling, Grout + Capture) via a `WaterUiSpec` / `applyWaterUi` helper that also populates `description` and `advanced` into both the schema and manifest entries.

---

## Key Concepts

### `WebParamBinding`
The central data structure. Each instance maps a stable public API identifier (e.g. `"water.gravity"`) to a `ControlRouter` key, carries a JSON `schema` (type, min/max/step, group, mode visibility, and now `description`/`advanced` where applicable) and an optional `uiManifest` (drawer placement, category ordering, dependency rules for the SPA), plus `apply` and `read` function objects. Gradient bindings bypass `ControlRouter` and read/write `ControlPanel` fields directly.

### Thread-Safety Model
CivetWeb runs its own worker thread pool. Handlers must never call `ControlRouter` or `ProjectionMapper` directly. Three mutex-protected queues bridge the threads:
- `pendingWelcome_` — new WebSocket connections awaiting their initial schema+state push.
- `pendingInbound_` — inbound WebSocket frames awaiting dispatch on the main thread.
- `pendingMaskReload_` / `pendingSpawnActivate_` — HTTP-triggered side effects that must execute on the main thread.

`update()` drains all queues and fires any pending callbacks every frame.

### WebSocket Protocol
Messages are JSON objects with a `"type"` discriminator. Key types:

| Direction | Type | Purpose |
|---|---|---|
| Server → Client | `paramSchema` | Full parameter schema + current values on connect |
| Server → Client | `fullState` | All current values, projection, preset, mask state |
| Server → Client | `paramChanged` | Single parameter change notification |
| Server → Client | `projectionChanged`, `presetLoaded`, `maskChanged`, `simulationReset` | Event broadcasts |
| Client → Server | `setParam` | Set a single parameter by public ID |
| Client → Server | `patchSettings` | Batched multi-parameter update with validation |
| Client → Server | `setProjectionCorner(s)`, `saveProjection`, `resetProjection`, `setProjectionCalibration`, `setProjectionGrid` | Projection mapper control |
| Client → Server | `getPresets`, `loadPreset` | Preset management |
| Client → Server | `resetSimulation`, `setMode` | Simulation lifecycle |

Responses use an `"ack"` message with `requestId` echo for reliable request/response pairing.

### HTTP REST Endpoints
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

Each frame in `ofApp::update()`:
1. `webControl_.emitParamChangedForChangedRouterKeys(controlRouter)` — scans `ControlRouter`'s dirty flags and broadcasts any changed parameters to all WebSocket clients.
2. `webControl_.update()` — drains the inbound/welcome queues and fires mask/spawn callbacks.

**Upstream dependencies:**
- `Controls/ControlRouter` — authoritative parameter store; all `setParam` writes go through it with `ControlSource::WebSocket`.
- `Controls/ControlPanel` — provides `ControlPanel` GUI reference for gradient field storage.
- `Controls/PresetManager` — preset listing and loading.
- `ProjectionMapper` — normalized corner coordinates for projection calibration.
- `SpawnConfig/SpawnConfigManager` — persistence layer for per-mask spawn region configs.

**Downstream consumers:**
- Browser SPA at `bin/data/web/` connects to `ws://localhost:8080/ws`.
- `ofApp` listens to three callback hooks (`onSimulationReset_`, `onMaskReload_`, `onSpawnConfigActivate_`) for side effects that require main-thread execution.
