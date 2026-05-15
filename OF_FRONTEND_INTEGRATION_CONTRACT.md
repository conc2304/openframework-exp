# OF Frontend Integration Contract
## FireplaceWaterfall — openFrameworks ↔ React/Nx Control App

**Last updated:** 2026-05-09  
**Source revision:** initial commit (20fada2)  
**Contract status:** Living document — sections marked `NOT IMPLEMENTED YET` describe the _planned_ shape agreed by the OF agent.

---

## Table of Contents

1. [Server / Runtime Information](#1-server--runtime-information)
2. [Current WebSocket Message Contract](#2-current-websocket-message-contract)
3. [Request/Ack Convention](#3-requestack-convention)
4. [Full State Snapshot Shape](#4-full-state-snapshot-shape)
5. [ControlRouter Parameter Registry](#5-controlrouter-parameter-registry)
6. [Modes](#6-modes)
7. [Presets](#7-presets)
8. [Projection Mapping / Corner Pinning Contract](#8-projection-mapping--corner-pinning-contract)
9. [Projection Warp Math / Shader Details](#9-projection-warp-math--shader-details)
10. [Current Mask / Image State](#10-current-mask--image-state)
11. [Mask/Image Upload Endpoint](#11-maskimage-upload-endpoint)
12. [Mask Processing / Rebuild Status](#12-mask-processing--rebuild-status)
13. [Static Frontend Build Serving](#13-static-frontend-build-serving)
14. [Threading / Main Thread Safety](#14-threading--main-thread-safety)
15. [Rate Limits / Performance Guidance](#15-rate-limits--performance-guidance)
16. [Development Mock Data](#16-development-mock-data)
17. [Known Missing Pieces / TODOs](#17-known-missing-pieces--todos)

---

## 1. Server / Runtime Information

| Property | Value |
|---|---|
| Protocol | HTTP 1.1 + WebSocket (CivetWeb embedded) |
| Host | `0.0.0.0` (all interfaces) |
| Port | **8080** (hardcoded in `ofApp::setup()`) |
| WebSocket path | `/ws` |
| HTTP base path | `/` |
| Static file root | `bin/data/web/` (absolute path resolved at runtime) |
| Index file | `index.html` (served automatically for `/`) |
| Directory listing | Disabled |
| Worker threads | 2 CivetWeb threads |
| CORS | **NOT IMPLEMENTED YET** — needed during local dev when React dev server runs on a different port |

### Endpoint summary

```
HTTP static:      http://<host>:8080/
WebSocket:        ws://<host>:8080/ws
Upload (planned): POST http://<host>:8080/api/mask/upload   [NOT IMPLEMENTED YET]
Mask image:       GET  http://<host>:8080/api/mask/current.png  [NOT IMPLEMENTED YET]
```

### Auto-detecting WebSocket URL from the browser

The React app is served _by the OF app itself_, so `window.location.hostname` and `window.location.port` will match the OF server.

```typescript
const wsUrl = `ws://${window.location.hostname}:${window.location.port || 8080}/ws`;
```

During development (React dev server on a different port), hard-code `ws://localhost:8080/ws` or read from an env var.

---

## 2. Current WebSocket Message Contract

### Currently Implemented Messages

#### Client → OF

| Type | Description | Status |
|---|---|---|
| `getParamSchema` | Request full parameter schema (definitions + current values) | **IMPLEMENTED** |
| `getState` | Request current values map | **IMPLEMENTED** |
| `setParam` | Set a single parameter value | **IMPLEMENTED** |

#### OF → Client

| Type | Description | Trigger | Status |
|---|---|---|---|
| `paramSchema` | Full schema + current values for all web-bound params | On connect OR explicit `getParamSchema` | **IMPLEMENTED** |
| `state` | Flat values map for all web-bound params | On connect OR explicit `getState` | **IMPLEMENTED** |
| `paramChanged` | Single param update broadcast | Whenever any web-bound param changes on main thread | **IMPLEMENTED** |
| `error` | Error response | On malformed message, unknown type, unknown param, bad value | **IMPLEMENTED** |

---

### `getParamSchema` (Client → OF)

```json
{ "type": "getParamSchema" }
```

**No additional fields.** OF replies immediately with a `paramSchema` message to the requesting client only.

---

### `getState` (Client → OF)

```json
{ "type": "getState" }
```

**No additional fields.** OF replies immediately with a `state` message to the requesting client only.

---

### `setParam` (Client → OF)

Sets one parameter. No acknowledgement is sent. Errors are returned as `error` messages.

```json
{
  "type": "setParam",
  "id": "<publicParamId>",
  "value": <number | boolean | string>
}
```

Value type must match the parameter's declared type:
- `float` → JSON number (clamped server-side to schema min/max)
- `bool` → JSON boolean
- `enum` → JSON string from the allowed options list

**Example — set brightness:**
```json
{ "type": "setParam", "id": "global.brightness", "value": 0.75 }
```

**Example — change mode:**
```json
{ "type": "setParam", "id": "experienceMode", "value": "fire" }
```

---

### `paramSchema` (OF → Client)

Sent automatically to every newly connected client, and in response to `getParamSchema`.

```json
{
  "type": "paramSchema",
  "params": [
    {
      "id": "global.brightness",
      "label": "Brightness",
      "type": "float",
      "min": 0.45,
      "max": 1.75,
      "step": 0.01,
      "value": 1.0,
      "group": "Global"
    },
    {
      "id": "experienceMode",
      "label": "Experience Mode",
      "type": "enum",
      "options": ["water", "fire", "tron", "pacman", "ant", "ink"],
      "value": "water",
      "group": "Global"
    },
    {
      "id": "app.imageFit",
      "label": "Image Fit",
      "type": "bool",
      "value": false,
      "group": "Global"
    },
    {
      "id": "ui.showGui",
      "label": "Show GUI",
      "type": "bool",
      "value": false,
      "group": "Global"
    },
    {
      "id": "ui.showDebug",
      "label": "Show Debug Panel",
      "type": "bool",
      "value": false,
      "group": "Global"
    },
    {
      "id": "layers.showMask",
      "label": "Show Mask",
      "type": "bool",
      "value": true,
      "group": "Global"
    },
    {
      "id": "layers.maskOpacity",
      "label": "Mask Opacity",
      "type": "float",
      "min": 0.0,
      "max": 1.0,
      "step": 0.01,
      "value": 1.0,
      "group": "Global"
    },
    {
      "id": "layers.invertMask",
      "label": "Invert Mask",
      "type": "bool",
      "value": false,
      "group": "Global"
    },
    {
      "id": "layers.showParticles",
      "label": "Show Particles",
      "type": "bool",
      "value": true,
      "group": "Global"
    },
    {
      "id": "layers.showWetness",
      "label": "Show Wetness",
      "type": "bool",
      "value": true,
      "group": "Global",
      "modes": ["water"]
    },
    {
      "id": "layers.showWaterField",
      "label": "Show Water Field",
      "type": "bool",
      "value": true,
      "group": "Global",
      "modes": ["water"]
    },
    {
      "id": "layers.showCalibration",
      "label": "Show Calibration",
      "type": "bool",
      "value": true,
      "group": "Global"
    },
    {
      "id": "layers.showSpawnSources",
      "label": "Show Spawn Sources",
      "type": "bool",
      "value": true,
      "group": "Global",
      "modes": ["water", "fire"]
    }
  ]
}
```

---

### `state` (OF → Client)

Sent automatically to every newly connected client, and in response to `getState`.

```json
{
  "type": "state",
  "values": {
    "global.brightness": 1.0,
    "experienceMode": "water",
    "app.imageFit": false,
    "ui.showGui": false,
    "ui.showDebug": false,
    "layers.showMask": true,
    "layers.maskOpacity": 1.0,
    "layers.invertMask": false,
    "layers.showParticles": true,
    "layers.showWetness": true,
    "layers.showWaterField": true,
    "layers.showCalibration": true,
    "layers.showSpawnSources": true
  }
}
```

---

### `paramChanged` (OF → All Clients)

Broadcast to **all** connected clients whenever a web-bound parameter changes (from any source: GUI, preset, keyboard, or another WebSocket client).

```json
{
  "type": "paramChanged",
  "id": "global.brightness",
  "value": 0.82
}
```

---

### `error` (OF → Client)

Sent to the requesting client only.

```json
{
  "type": "error",
  "message": "Unknown parameter id",
  "id": "bad.param.id"
}
```

The `id` field is omitted for non-param errors (e.g. malformed JSON, missing type field).

---

### NOT IMPLEMENTED YET — Planned Messages

The following message types are part of the integration contract but are **not yet implemented** in OF. Frontend must not send them until each is wired. Planned shapes are documented here so frontend agents can build against them.

#### `requestState` (Client → OF) — NOT IMPLEMENTED YET
Alias for `getState` with optional `requestId` for the ack pattern. Use `getState` for now.

#### `setMode` (Client → OF) — NOT IMPLEMENTED YET
Convenience alias. Use `setParam` with `id: "experienceMode"` today.
```json
{ "type": "setMode", "requestId": "abc", "mode": "fire" }
```

#### `loadPreset` (Client → OF) — NOT IMPLEMENTED YET
```json
{ "type": "loadPreset", "requestId": "abc", "presetId": "fire_soft_embers" }
```

#### `setProjectionCorner` (Client → OF) — NOT IMPLEMENTED YET
```json
{
  "type": "setProjectionCorner",
  "requestId": "abc",
  "index": 0,
  "x": 0.02,
  "y": 0.01
}
```

#### `setProjectionCorners` (Client → OF) — NOT IMPLEMENTED YET
```json
{
  "type": "setProjectionCorners",
  "requestId": "abc",
  "corners": [
    { "x": 0.0, "y": 0.0 },
    { "x": 1.0, "y": 0.0 },
    { "x": 1.0, "y": 1.0 },
    { "x": 0.0, "y": 1.0 }
  ]
}
```

#### `saveProjection` (Client → OF) — NOT IMPLEMENTED YET
```json
{ "type": "saveProjection", "requestId": "abc" }
```

#### `resetProjection` (Client → OF) — NOT IMPLEMENTED YET
```json
{ "type": "resetProjection", "requestId": "abc" }
```

#### `setProjectionCalibration` (Client → OF) — NOT IMPLEMENTED YET
```json
{ "type": "setProjectionCalibration", "requestId": "abc", "enabled": true }
```

#### `setProjectionGrid` (Client → OF) — NOT IMPLEMENTED YET
Toggles the calibration overlay grid visible on the projector output.
```json
{ "type": "setProjectionGrid", "requestId": "abc", "visible": true }
```

#### `modeChanged` (OF → Client) — NOT IMPLEMENTED YET
Broadcast when mode changes.
```json
{ "type": "modeChanged", "mode": "fire" }
```

#### `presetChanged` (OF → Client) — NOT IMPLEMENTED YET
```json
{ "type": "presetChanged", "presetId": "fire_soft_embers" }
```

#### `projectionChanged` (OF → Client) — NOT IMPLEMENTED YET
```json
{
  "type": "projectionChanged",
  "corners": [
    { "x": 0.0, "y": 0.0 },
    { "x": 1.0, "y": 0.0 },
    { "x": 1.0, "y": 1.0 },
    { "x": 0.0, "y": 1.0 }
  ]
}
```

#### `maskChanged` (OF → Client) — NOT IMPLEMENTED YET
```json
{
  "type": "maskChanged",
  "mask": {
    "id": "current",
    "name": "fireplace_mask.png",
    "width": 1024,
    "height": 1024,
    "imageUrl": "/api/mask/current.png?v=12345",
    "source": "default"
  },
  "derivedMapsReady": true
}
```

#### `ack` (OF → Client) — NOT IMPLEMENTED YET
```json
{ "type": "ack", "requestId": "abc123", "ok": true }
```

Error ack:
```json
{ "type": "ack", "requestId": "abc123", "ok": false, "error": "Unknown parameter id" }
```

---

## 3. Request/Ack Convention

### Current state (implemented)

There is **no `requestId` or `ack` pattern** in the current implementation.

- `setParam` is fire-and-forget. The OF app applies the value or sends an `error` message.
- `getParamSchema` and `getState` reply directly without a correlation ID.
- Errors are delivered as `{ "type": "error", "message": "...", "id": "..." }`.

### Planned ack pattern — NOT IMPLEMENTED YET

When implemented, every client message will optionally include a `requestId` string. If present, OF echoes it in an `ack` reply.

```json
// Request
{ "type": "setParam", "requestId": "req-001", "id": "global.brightness", "value": 0.5 }

// Success ack
{ "type": "ack", "requestId": "req-001", "ok": true }

// Failure ack
{ "type": "ack", "requestId": "req-001", "ok": false, "error": "Unknown parameter id" }
```

**Transport failures** (WebSocket disconnect) are distinguishable from **command failures** (`ok: false`) by the absence of any response.

**Broadcasts** (e.g. `paramChanged`) are sent to all connected clients regardless of which client triggered the change. Clients should not rely on receiving a `paramChanged` echo as confirmation — use the `ack` pattern for that.

---

## 4. Full State Snapshot Shape

On connect the OF app sends two messages in sequence:
1. `paramSchema` — full schema with labels, types, ranges, groups, and current values
2. `state` — flat `{ values: { id: value, ... } }` map

### Currently exposed parameters

| Public ID | Router Key | Type | Min | Max | Step | Default | Group |
|---|---|---|---|---|---|---|---|
| `global.brightness` | `render.globalBrightness` | float | 0.45 | 1.75 | 0.01 | 1.0 | Global |
| `experienceMode` | `app.experienceMode` | enum | — | — | — | `"water"` | Global |
| `app.imageFit` | `app.imageFit` | bool | — | — | — | `false` | Global |
| `ui.showGui` | `ui.showGui` | bool | — | — | — | `false` | Global |
| `ui.showDebug` | `ui.showDebug` | bool | — | — | — | `false` | Global |
| `layers.showMask` | `layers.showMask` | bool | — | — | — | `true` | Global |
| `layers.maskOpacity` | `layers.maskOpacity` | float | 0.0 | 1.0 | 0.01 | 1.0 | Global |
| `layers.invertMask` | `layers.invertMask` | bool | — | — | — | `false` | Global |
| `layers.showParticles` | `layers.showParticles` | bool | — | — | — | `true` | Global |
| `layers.showWetness` | `layers.showWetness` | bool | — | — | — | `true` | Global |
| `layers.showWaterField` | `layers.showWaterField` | bool | — | — | — | `true` | Global |
| `layers.showCalibration` | `layers.showCalibration` | bool | — | — | — | `true` | Global |
| `layers.showSpawnSources` | `layers.showSpawnSources` | bool | — | — | — | `true` | Global |

> **Note:** The remaining ~182 router parameters exist in OF (see Section 5) but are not yet exposed via the web API. They can only be changed via the ofxGui panel, keyboard, or presets today.

### Planned full state shape — NOT IMPLEMENTED YET

When the full parameter registry is exposed over WebSocket, the state snapshot will additionally include:

```json
{
  "type": "fullState",
  "mode": "water",
  "preset": null,
  "fps": 60.0,
  "simWidth": 640,
  "simHeight": 360,
  "projection": {
    "corners": [
      { "x": 0.0, "y": 0.0 },
      { "x": 1.0, "y": 0.0 },
      { "x": 1.0, "y": 1.0 },
      { "x": 0.0, "y": 1.0 }
    ],
    "calibrationEnabled": false
  },
  "mask": {
    "id": "current",
    "name": "fireplace_mask.png",
    "width": 1024,
    "height": 1024,
    "imageUrl": "/api/mask/current.png?v=0",
    "source": "default"
  },
  "values": { "...": "..." }
}
```

---

## 5. ControlRouter Parameter Registry

The OF app has **187 routed parameter keys** across 8 mode groups plus shared groups.  
All keys are stable string constants defined in `src/Controls/ControlKeys.h`.  
All default values and types are in `src/Controls/ControlState.h`.  
GUI ranges come from `src/Controls/ControlPanel.h`.

### Currently web-exposed (5 of 187)

See Section 4. The MVP bindings are defined in `src/WebControl/WebParamBindings.cpp :: makeMvpWebBindings()`.

### Full registry — NOT FULLY EXPOSED VIA WEB YET

The table below documents the complete registry. All parameters exist in `ControlRouter` today and can be set via `setFloat()` / `setInt()` / `setBool()`. They are not yet bound to web public IDs in `WebParamBindings.cpp`.

#### App / UI / Layers group

| Router Key | C++ Type | Default | Min | Max | Notes |
|---|---|---|---|---|---|
| `app.imageFit` | int | 0 | 0 | 1 | 0=Centered, 1=FullScreen |
| `app.experienceMode` | int | 0 | 0 | 7 | Web-exposed as `experienceMode` enum |
| `ui.showGui` | bool | false | — | — | Web-exposed (Global group) |
| `ui.showDebug` | bool | false | — | — | Web-exposed (Global group) |
| `layers.showMask` | bool | true | — | — | Web-exposed (Global group) |
| `layers.maskOpacity` | float | 1.0 | 0.0 | 1.0 | Web-exposed (Global group) |
| `layers.invertMask` | bool | false | — | — | Web-exposed (Global group) |
| `layers.showParticles` | bool | true | — | — | Web-exposed (Global group) |
| `layers.showWetness` | bool | true | — | — | Web-exposed (Global group) |
| `layers.showWaterField` | bool | true | — | — | Web-exposed (Global group) |
| `layers.showCalibration` | bool | true | — | — | Web-exposed (Global group) |
| `layers.showSpawnSources` | bool | true | — | — | Web-exposed (Global group) |

#### Water / Spawning group

| Router Key | C++ Type | Default | Min | Max |
|---|---|---|---|---|
| `water.spawnBandHeight` | int | 16 | 4 | 96 |
| `water.minSpawnChannelWidth` | int | 4 | 1 | 64 |
| `water.spawnJitter` | float | 2.0 | 0.0 | 16.0 |
| `water.minParticleLife` | float | 5.0 | 0.5 | 60.0 |
| `water.maxParticleLife` | float | 10.0 | 0.5 | 90.0 |
| `water.spawnRate` | float | 72.0 | 0.0 | 220.0 |
| `water.gravity` | float | 520.0 | 80.0 | 1400.0 |
| `water.drag` | float | 1.15 | 0.0 | 8.0 |
| `water.particleSize` | float | 3.5 | 0.5 | 14.0 | Web-exposed as `water.particleSize` with range 1–20 |
| `water.particleAlpha` | float | 0.2 | 0.0 | 1.0 |
| `water.particleHighlightSize` | float | 1.0 | 0.25 | 4.0 |
| `water.renderParticleHighlights` | bool | true | — | — |
| `water.driftAmount` | float | 22.0 | 0.0 | 80.0 |
| `water.bounce` | float | 0.38 | 0.0 | 1.0 |
| `water.surfaceFriction` | float | 0.22 | 0.0 | 1.0 |
| `water.slideStrength` | float | 0.72 | 0.0 | 1.0 |
| `water.collisionRandomness` | float | 22.0 | 0.0 | 120.0 |
| `water.groutCaptureStrength` | float | 1.0 | 0.0 | 1.5 |
| `water.groutPullForce` | float | 280.0 | 0.0 | 900.0 |
| `water.channelFriction` | float | 2.4 | 0.0 | 12.0 |
| `water.captureThreshold` | float | 0.2 | 0.0 | 0.55 |
| `water.escapeChance` | float | 0.028 | 0.0 | 0.2 |
| `water.wetnessDepositAmount` | float | 0.08 | 0.0 | 0.5 |
| `water.wetnessDecayRate` | float | 0.985 | 0.9 | 0.9995 |
| `water.wetnessDiffusion` | float | 0.08 | 0.0 | 0.45 |
| `water.wetnessMax` | float | 2.0 | 0.25 | 6.0 |
| `water.poolDepositMultiplier` | float | 2.2 | 1.0 | 6.0 |
| `water.poolThreshold` | float | 48.0 | 8.0 | 200.0 |
| `water.waterDepositAmount` | float | 0.045 | 0.0 | 0.35 |
| `water.waterMax` | float | 3.0 | 0.5 | 8.0 |
| `water.waterEvaporation` | float | 0.9988 | 0.99 | 0.99995 |
| `water.waterFlow` | float | 0.32 | 0.05 | 0.55 |
| `water.waterHeadGravity` | float | 0.45 | 0.0 | 1.2 |
| `water.waterFlowIterations` | int | 2 | 1 | 6 |
| `water.waterLateralDiffusion` | float | 0.12 | 0.0 | 0.45 |
| `water.waterDepositRadius` | float | 2.5 | 0.5 | 5.0 |
| `water.waterStreamThreshold` | float | 0.08 | 0.0 | 3.0 |
| `water.waterPoolThreshold` | float | 1.25 | 0.01 | 3.0 |
| `water.waterRenderOpacity` | float | 0.95 | 0.1 | 1.5 |
| `water.waterRenderBrightness` | float | 1.15 | 0.3 | 2.0 |

#### Render / Polish group

| Router Key | C++ Type | Default | Min | Max |
|---|---|---|---|---|
| `render.globalBrightness` | float | 1.0 | 0.45 | 1.75 | Web-exposed as `global.brightness` with range 0–1 |
| `render.globalGlowIntensity` | float | 0.48 | 0.0 | 1.35 |
| `render.glowEnabled` | bool | true | — | — |
| `render.glowHiRes` | bool | true | — | — |
| `render.waterCyanMix` | float | 0.52 | 0.0 | 1.0 |
| `render.pacmanEaterWarmth` | float | 0.55 | 0.0 | 1.0 |

#### Tron group

| Router Key | C++ Type | Default | Min | Max |
|---|---|---|---|---|
| `tron.agentCount` | int | 96 | 0 | 600 |
| `tron.speed` | float | 85.0 | 0.0 | 420.0 |
| `tron.trailDecay` | float | 0.985 | 0.9 | 0.9999 |
| `tron.trailBrightness` | float | 0.7 | 0.0 | 3.0 |
| `tron.lookAheadDistance` | float | 16.0 | 2.0 | 64.0 |
| `tron.lookAheadSamples` | int | 4 | 1 | 24 |
| `tron.steeringAngle` | float | 90.0 | 0.0 | 180.0 |
| `tron.steeringStep` | float | 15.0 | 5.0 | 60.0 |
| `tron.forwardBias` | float | 1.0 | 0.0 | 4.0 |
| `tron.centeringStrength` | float | 0.6 | 0.0 | 4.0 |
| `tron.turnSmoothness` | float | 0.25 | 0.0 | 1.0 |
| `tron.trailPulse` | float | 0.1 | 0.0 | 0.35 |

#### Pacman group

| Router Key | C++ Type | Default | Min | Max |
|---|---|---|---|---|
| `pacman.speed` | float | 78.0 | 0.0 | 380.0 |
| `pacman.pelletSpacing` | int | 14 | 4 | 48 |
| `pacman.pelletRadius` | float | 7.0 | 2.0 | 28.0 |
| `pacman.pelletBrightness` | float | 0.95 | 0.0 | 2.0 |
| `pacman.lookAheadDistance` | float | 20.0 | 2.0 | 64.0 |
| `pacman.forwardBias` | float | 1.05 | 0.0 | 4.0 |
| `pacman.pelletAttraction` | float | 1.4 | 0.0 | 6.0 |
| `pacman.turnSmoothness` | float | 0.3 | 0.0 | 1.0 |
| `pacman.chaserCount` | int | 3 | 0 | 12 |
| `pacman.chaserSpeed` | float | 70.0 | 0.0 | 420.0 |
| `pacman.chaserAttraction` | float | 1.6 | 0.0 | 6.0 |
| `pacman.chaserWander` | float | 0.35 | 0.0 | 2.0 |
| `pacman.captureRadius` | float | 9.0 | 1.0 | 48.0 |
| `pacman.ghostChaseChance` | float | 0.35 | 0.0 | 1.0 |
| `pacman.ghostMinScatterTime` | float | 3.0 | 0.25 | 30.0 |
| `pacman.ghostMaxScatterTime` | float | 8.0 | 0.25 | 60.0 |
| `pacman.ghostMinChaseTime` | float | 1.5 | 0.1 | 20.0 |
| `pacman.ghostMaxChaseTime` | float | 4.0 | 0.1 | 30.0 |
| `pacman.ghostCooldownTime` | float | 2.0 | 0.0 | 30.0 |
| `pacman.ghostCaptureOnlyInChase` | bool | true | — | — |
| `pacman.useEdgeTunnels` | bool | true | — | — |
| `pacman.edgeSearchBand` | int | 16 | 4 | 64 |
| `pacman.minEdgeOpening` | int | 4 | 1 | 32 |
| `pacman.edgeEntryInset` | int | 6 | 1 | 24 |
| `pacman.debugEdgeTunnels` | bool | false | — | — |
| `pacman.stuckFrameLimit` | int | 60 | 8 | 240 |
| `pacman.minProgressDistance` | float | 0.5 | 0.05 | 4.0 |
| `pacman.recoverySearchRadius` | int | 12 | 2 | 48 |
| `pacman.offscreenMargin` | float | 4.0 | 0.0 | 24.0 |

#### Reaction Diffusion group (Gray–Scott)

| Router Key | C++ Type | Default | Min | Max |
|---|---|---|---|---|
| `rd.feed` | float | 0.078 | 0.01 | 0.1 |
| `rd.kill` | float | 0.061 | 0.02 | 0.1 |
| `rd.diffusionA` | float | 1.0 | 0.0 | 2.0 |
| `rd.diffusionB` | float | 0.5 | 0.0 | 2.0 |
| `rd.dt` | float | 1.0 | 0.05 | 3.0 |
| `rd.scale` | float | 1.0 | 0.2 | 6.0 |
| `rd.colorMix` | float | 0.0 | 0.0 | 1.0 |
| `rd.resetTrigger` | int | 0 | 0 | 1000000 | monotonic stamp; increment to reset |
| `rd.constrainToGrout` | bool | true | — | — |
| `rd.maskStrength` | float | 0.85 | 0.0 | 1.0 |
| `rd.stoneBleed` | float | 0.12 | 0.0 | 1.0 |
| `rd.groutSeedBias` | float | 1.0 | 0.0 | 1.0 |
| `rd.edgeDarkening` | float | 0.3 | 0.0 | 1.0 |
| `rd.debugGroutOverlay` | bool | false | — | — |
| `rd.iterationsPerFrame` | int | 6 | 1 | 32 |
| `rd.seedCount` | int | 22 | 1 | 48 |
| `rd.seedRadiusMin` | int | 3 | 2 | 24 |
| `rd.seedRadiusMax` | int | 8 | 2 | 24 |
| `rd.seedStrength` | float | 1.0 | 0.05 | 2.0 |
| `rd.autoSeedEnabled` | bool | true | — | — |
| `rd.autoSeedRate` | float | 1.2 | 0.0 | 4.0 |
| `rd.autoSeedAmount` | float | 0.65 | 0.0 | 1.0 |
| `rd.autoSeedRadius` | int | 4 | 1 | 12 |
| `rd.autoSeedJitter` | float | 1.0 | 0.0 | 8.0 |
| `rd.movingEmittersEnabled` | bool | false | — | — |
| `rd.emitterCount` | int | 4 | 0 | 24 |
| `rd.emitterSpeed` | float | 14.0 | 0.0 | 80.0 |
| `rd.emitterDepositAmount` | float | 0.22 | 0.0 | 1.0 |
| `rd.emitterDepositRadius` | float | 2.5 | 0.5 | 8.0 |
| `rd.advectionEnabled` | bool | false | — | — |
| `rd.advectionX` | float | 0.35 | -1.0 | 1.0 |
| `rd.advectionY` | float | 0.12 | -1.0 | 1.0 |
| `rd.advectionStrength` | float | 0.06 | 0.0 | 0.5 |
| `rd.renderContrast` | float | 1.45 | 0.2 | 4.0 |
| `rd.renderBrightness` | float | 1.15 | 0.1 | 3.0 |
| `rd.renderThreshold` | float | 0.5 | 0.0 | 1.0 |
| `rd.renderGamma` | float | 0.88 | 0.2 | 3.0 |
| `rd.renderThresholdLow` | float | 0.02 | 0.0 | 0.98 |
| `rd.renderThresholdHigh` | float | 0.55 | 0.02 | 1.0 |
| `rd.palette` | int | 0 | 0 | 3 |
| `rd.pulseAmount` | float | 0.06 | 0.0 | 0.5 |
| `rd.pulseSpeed` | float | 1.4 | 0.0 | 6.0 |
| `rd.renderMode` | int | 0 | 0 | 3 |
| `rd.debugSeedStamp` | int | 0 | 0 | 1000000 | monotonic stamp |
| `rd.resolutionScale` | float | 0.25 | 0.25 | 1.0 |
| `rd.quality` | int | 0 | 0 | 2 | 0=Low, 1=Medium, 2=High |
| `rd.maxUpdateMs` | float | 10.0 | 0.0 | 50.0 |
| `rd.debugMetricsInterval` | float | 0.25 | 0.0 | 2.0 |

#### Fire group

| Router Key | C++ Type | Default | Min | Max |
|---|---|---|---|---|
| `fire.spawnRate` | float | 140.0 | 0.0 | 400.0 |
| `fire.riseSpeed` | float | 120.0 | 10.0 | 420.0 |
| `fire.driftAmount` | float | 35.0 | 0.0 | 120.0 |
| `fire.turbulence` | float | 18.0 | 0.0 | 80.0 |
| `fire.particleSize` | float | 4.2 | 0.5 | 14.0 |
| `fire.particleLifetime` | float | 2.4 | 0.2 | 8.0 |
| `fire.glowIntensity` | float | 1.0 | 0.0 | 2.0 |
| `fire.flickerAmount` | float | 0.22 | 0.0 | 1.0 |
| `fire.wallEnergyLoss` | float | 0.14 | 0.0 | 1.2 |
| `fire.wallDeflectStrength` | float | 0.78 | 0.0 | 2.0 |
| `fire.wallRedirectAttempts` | int | 16 | 4 | 24 |
| `fire.stuckFrameLimit` | int | 72 | 8 | 240 |

#### Ant / Slime group

| Router Key | C++ Type | Default | Min | Max |
|---|---|---|---|---|
| `ant.agentCount` | int | 48 | 0 | 256 |
| `ant.speed` | float | 62.0 | 0.0 | 280.0 |
| `ant.turnRate` | float | 2.4 | 0.1 | 8.0 |
| `ant.pheromoneDeposit` | float | 0.35 | 0.0 | 2.0 |
| `ant.pheromoneDecay` | float | 0.992 | 0.85 | 0.9999 |
| `ant.pheromoneDiffusion` | float | 0.12 | 0.0 | 0.5 |
| `ant.followStrength` | float | 1.1 | 0.0 | 4.0 |
| `ant.showAgents` | bool | true | — | — |
| `ant.wallTurnRandomness` | float | 0.35 | 0.0 | 1.5 |
| `ant.stuckFrameLimit` | int | 60 | 4 | 240 |
| `ant.recoverySearchRadius` | int | 12 | 2 | 48 |

#### Ink / Watercolor group

| Router Key | C++ Type | Default | Min | Max |
|---|---|---|---|---|
| `ink.sourceCount` | int | 4 | 0 | 32 |
| `ink.emissionRate` | float | 2.8 | 0.0 | 24.0 |
| `ink.sourceDrift` | float | 0.55 | 0.0 | 3.0 |
| `ink.sourceJitter` | float | 0.2 | 0.0 | 2.0 |
| `ink.diffusion` | float | 0.42 | 0.0 | 1.0 |
| `ink.decay` | float | 0.9965 | 0.92 | 0.99995 |
| `ink.stainPersistence` | float | 0.32 | 0.0 | 1.0 |
| `ink.groutConstraint` | float | 0.82 | 0.0 | 1.0 |
| `ink.groutPreference` | float | 0.45 | 0.0 | 3.0 |
| `ink.stoneBleed` | float | 0.14 | 0.01 | 1.0 |
| `ink.flowBiasX` | float | 0.0 | -0.35 | 0.35 |
| `ink.flowBiasY` | float | 0.09 | -0.35 | 0.45 |
| `ink.turbulence` | float | 0.14 | 0.0 | 1.2 |
| `ink.opacity` | float | 0.62 | 0.0 | 1.0 |
| `ink.brightness` | float | 1.05 | 0.2 | 2.5 |
| `ink.edgeSoftness` | float | 0.5 | 0.0 | 1.0 |
| `ink.colorR` | float | 0.28 | 0.0 | 1.0 |
| `ink.colorG` | float | 0.42 | 0.0 | 1.0 |
| `ink.colorB` | float | 0.92 | 0.0 | 1.0 |

---

## 6. Modes

All experience mode switching goes through `setParam` with `id: "experienceMode"`.

| Web API ID | Internal Enum | Label | Ordinal | Status |
|---|---|---|---|---|
| `water` | `ExperienceMode::Water` | Water | 0 | **IMPLEMENTED** |
| `tron` | `ExperienceMode::Tron` | Tron | 1 | **IMPLEMENTED** |
| `pacman` | `ExperienceMode::PacmanAuto` | PacmanAuto | 2 | **IMPLEMENTED** (auto-play only) |
| `pacman` | `ExperienceMode::PacmanPlayer` | PacmanPlayer | 3 | Placeholder — not functional |
| `rd` | `ExperienceMode::ReactionDiffusion` | ReactionDiffusion | 4 | **IMPLEMENTED** |
| `fire` | `ExperienceMode::Fire` | Fire | 5 | **IMPLEMENTED** |
| `ant` | `ExperienceMode::Ant` | Ant | 6 | **IMPLEMENTED** |
| `ink` | `ExperienceMode::Ink` | Ink | 7 | **IMPLEMENTED** |

> `PacmanPlayer` maps to the same web ID `"pacman"` as `PacmanAuto`. The web API does not expose player mode separately — both ordinals resolve to `"pacman"` in `webExperienceModeToString()`.

**Setting a mode:**
```json
{ "type": "setParam", "id": "experienceMode", "value": "fire" }
```

**Mode metadata** (labels, descriptions, defaults) — NOT IMPLEMENTED YET in state. Frontend should use the table above as static config.

---

## 7. Presets

The `PresetManager` loads JSON files from `bin/data/presets/` at startup and applies them via `ControlRouter`. There are **no preset messages in the current WebSocket API**.

### Planned preset messages — NOT IMPLEMENTED YET

#### Loading a preset
```json
{ "type": "loadPreset", "requestId": "abc", "presetId": "fire_soft_embers" }
```

#### Preset list in state snapshot (planned)
```json
{
  "presets": [
    {
      "id": "fire_soft_embers",
      "label": "Soft Embers",
      "description": "Gentle upward ember flow",
      "mode": "fire",
      "tags": ["fire", "pi-safe"],
      "piSafe": true
    }
  ]
}
```

Frontend should filter preset list by current `experienceMode` to show only relevant presets.

---

## 8. Projection Mapping / Corner Pinning Contract

### Coordinate system

- **Storage format:** Normalized `[0.0, 1.0]` in both axes. All JSON reads and writes use normalized coordinates.
- **Origin:** Top-left = `(0, 0)`, bottom-right = `(1, 1)`.
- **Screen pixels:** Computed at runtime as `cornersNorm[i] * windowSize`. Never stored as pixels.

### Corner order (index → label)

```
Index 0 = Top-Left     (TL)  default: { x: 0.0, y: 0.0 }
Index 1 = Top-Right    (TR)  default: { x: 1.0, y: 0.0 }
Index 2 = Bottom-Right (BR)  default: { x: 1.0, y: 1.0 }
Index 3 = Bottom-Left  (BL)  default: { x: 0.0, y: 1.0 }
```

This matches the calibration overlay labels in `ProjectionMapper.cpp::drawCalibrationOverlay()`:
```cpp
const char * labels[4] = {"0 TL", "1 TR", "2 BR", "3 BL"};
```

### Calibration JSON file

- **Path:** `bin/data/projection_calibration.json` (relative to `bin/data/`, resolved by `ofToDataPath()`)
- **Format:**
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
}
  ```

### Current interaction model

Projection calibration is currently **keyboard and mouse only**:
- `c` / `C` — toggle calibration mode overlay
- `s` / `S` — save corners to `projection_calibration.json`
- `l` / `L` — load corners from `projection_calibration.json`
- `R` / `'` — reset corners to identity
- Arrow keys — nudge selected corner (1 px; Shift = 10 px)
- Mouse drag — drag corner handles (14 px radius)

### WebSocket calibration API — NOT IMPLEMENTED YET

See Section 2 for planned message shapes: `setProjectionCorner`, `setProjectionCorners`, `saveProjection`, `resetProjection`, `setProjectionCalibration`, `setProjectionGrid`.

**Planned behavior:**
- Corner updates applied immediately (live preview on projector)
- `saveProjection` writes to disk
- `resetProjection` resets to identity (does not save)
- `setProjectionCalibration { enabled: true }` toggles overlay on projector screen
- Broadcasts `projectionChanged` to all clients after each change

---

## 9. Projection Warp Math / Shader Details

### Warp method

The OF app uses **bilinear quad warp** via a subdivided mesh grid — not homography/perspective warp and not mesh warp.

**Implementation:** `ProjectionMapper` (`src/ProjectionMapper.h/cpp`)

- Scene is rendered to `finalSceneFbo` (an `ofFbo`) at the simulation resolution (`640×360`).
- `ProjectionMapper::draw(finalSceneFbo.getTexture())` warps the FBO texture to the window.
- The mesh is a **16×16 grid** (`kWarpGridDetailX = kWarpGridDetailY = 16`), producing 15×15 = 225 quad cells.
- Each vertex position is bilinearly interpolated from the 4 corners:
  ```
  left  = mix(corners[0], corners[3], v)   // TL → BL vertical blend
  right = mix(corners[1], corners[2], v)   // TR → BR vertical blend
  pos   = mix(left, right, u)              // horizontal blend
  ```
- UV coordinates run from `(0, 0)` to `(texWidth, texHeight)` in texel space (non-normalized, matching `ofFbo`'s GL convention).
- Corners are in **output screen (window) pixel space** after normalization is applied.

### No custom shader

There is **no warp shader**. The warp is done CPU-side by rebuilding the mesh when corners change, then drawing via the standard openFrameworks texture bind + mesh draw. The glow compositor (`GlowCompositor`) has a separable blur shader, but that is unrelated to the warp.

### Frontend projection preview approximation

For a faithful browser-side preview, replicate the bilinear grid warp:

1. Sample the 4 corner positions (normalized).
2. For each preview pixel `(u, v)` in `[0,1]²`:
   ```
   left  = lerp(topLeft,     bottomLeft,  v)
   right = lerp(topRight,    bottomRight, v)
   pos   = lerp(left, right, u)
   ```
3. Draw a CSS `perspective` transform or a canvas-based quad warp at the same resolution.

> Because this is bilinear (not perspective), a CSS `perspective` transform will not match exactly. Use a WebGL shader or a canvas subdivided mesh for high-fidelity preview.

---

## 10. Current Mask / Image State

### Current behavior

- The fireplace mask is loaded from disk at startup: `bin/data/images/fireplace_mask.png`
- Derived maps (stone, grout, collision, attraction, boundary normals) are computed once on load.
- **No dynamic image upload or HTTP image serving is implemented.**
- The current mask is not accessible over HTTP.

### Planned mask state — NOT IMPLEMENTED YET

```json
{
  "mask": {
    "id": "current",
    "name": "fireplace_mask.png",
    "width": 1024,
    "height": 1024,
    "imageUrl": "/api/mask/current.png?v=0",
    "updatedAt": "2026-05-09T00:00:00Z",
    "source": "default"
  }
}
```

`source` values: `"default"` (disk), `"uploaded"` (runtime upload).

`imageUrl` uses a version query parameter for cache busting. Increment `v` whenever the mask changes.

---

## 11. Mask/Image Upload Endpoint

**NOT IMPLEMENTED YET**

### Planned endpoint

```
POST /api/mask/upload
Content-Type: multipart/form-data
Field name: file
```

### Planned accepted formats
- `image/png`
- `image/jpeg`
- `image/webp`

### Planned behavior

1. OF receives the uploaded file.
2. Saves to `bin/data/images/uploaded_mask.png` (or similar).
3. Calls `ImageMapProcessor::reload()` to reprocess all derived maps.
4. Restarts the active simulation (equivalent to keyboard `r`).
5. Broadcasts `maskChanged` to all WebSocket clients.

### Planned response

```json
{
  "ok": true,
  "mask": {
    "id": "uploaded-1",
    "name": "my-mask.png",
    "width": 1024,
    "height": 1024,
    "imageUrl": "/api/mask/current.png?v=1",
    "source": "uploaded"
  }
}
```

### Planned error response

```json
{
  "ok": false,
  "error": "Unsupported file type"
}
```

### Notes

- OF does **not** expect a black/white mask specifically. The image is processed by `ImageMapProcessor` which extracts stone vs. grout from pixel values. Darker pixels = stone (collision), brighter regions = grout (channels).
- The frontend may upload a ready-made mask or a captured/edited image — whatever the user uploads is used directly.
- Max file size: **NOT DEFINED YET** — suggest 10 MB limit.
- OF does **not** resize images — the image is used at its native resolution. Simulation runs at 640×360 internally; the mask is resampled by openFrameworks on load.
- Derived maps are rebuilt synchronously on the main thread after upload (may cause a frame hitch).

---

## 12. Mask Processing / Rebuild Status

**NOT IMPLEMENTED YET**

### Planned status messages

Processing started:
```json
{ "type": "maskProcessing", "processing": true }
```

Processing complete:
```json
{
  "type": "maskChanged",
  "mask": {
    "id": "uploaded-1",
    "name": "my-mask.png",
    "width": 1024,
    "height": 1024,
    "imageUrl": "/api/mask/current.png?v=1",
    "source": "uploaded"
  },
  "derivedMapsReady": true
}
```

---

## 13. Static Frontend Build Serving

### How static files are served

- CivetWeb serves everything under `bin/data/web/` at `/`.
- `index.html` is the default for `/`.
- Directory listing is **disabled**.
- The server runs on `0.0.0.0:8080` so it is reachable from other devices on the same LAN (e.g. phone, Rock Pi).

### Deployment

```
OF static web root:    bin/data/web/
Nx build output:       dist/apps/fireplace-control-shell/
Deployment step:       cp -r dist/apps/fireplace-control-shell/* bin/data/web/
```

### Index fallback (SPA routing) — NOT IMPLEMENTED YET

CivetWeb does **not** natively serve `index.html` for unknown paths (e.g. `/control/calibration`). Deep-link SPA routing will 404.

**Options:**
1. Use hash-based routing in React (`#/calibration`) — no server change needed.
2. Add a CivetWeb error handler that returns `index.html` for 404s — requires OF-side change.

**Recommendation:** Use hash routing in the React app until the OF server adds 404→index fallback.

### Asset paths

All assets (JS, CSS, images) must be at the root `/` with no sub-path prefix. Use `base: "/"` in Vite config (or equivalent).

### Cache headers

**NOT CONFIGURED.** CivetWeb defaults apply. For cache-busted assets (content-hash filenames from Vite), this is fine. For `index.html`, the browser may cache it — add `Cache-Control: no-cache` once the OF server supports custom headers.

### App path

The app is served at **`/`**, not at `/control` or any sub-path.

---

## 14. Threading / Main Thread Safety

### Architecture

```
CivetWeb worker threads (2)
  ↓ enqueue via mutex
  pendingInbound_ / pendingWelcome_
  ↑ drain in ofApp::update() (main thread)
  ControlRouter::setFloat/setInt/setBool
```

### Details

| Concern | Behavior |
|---|---|
| Inbound WebSocket messages | **Queued** on CivetWeb worker threads; processed on main thread in `update()` |
| Welcome (schema + state) | Queued; sent on main thread in `processPendingWelcomes()` |
| `ControlRouter` mutations | **Main thread only.** Worker threads never touch `ControlRouter`. |
| Outbound `paramChanged` broadcasts | Emitted from main thread via `emitParamChangedForChangedRouterKeys()` |
| Uploads | **NOT IMPLEMENTED** — when implemented, file write should be off-thread, but `ImageMapProcessor::reload()` and simulation restart must happen on main thread |
| Thread safety mechanism | `std::mutex` on `wsClients_`, `pendingWelcome_`, `pendingInbound_` |

### Frontend implications

- Slider updates sent faster than one frame (~16 ms at 60 fps) may pile up in the queue. The OF app processes all queued messages each frame, but only the last value for a given parameter matters.
- **Throttle all slider/drag updates** to at most one message per 30–60 ms to avoid queue buildup.
- Corner drag updates sent faster than 30 ms will be processed but may not visibly differ.
- The OF app broadcasts `paramChanged` for every changed parameter every frame. A single `setParam` will result in at most one `paramChanged` echo.

---

## 15. Rate Limits / Performance Guidance

| Interaction | Recommended interval | Notes |
|---|---|---|
| Slider drag (`setParam` float) | **50 ms** throttle | ~20 msg/sec; main thread processes each frame at 60 fps |
| Corner drag (`setProjectionCorner`) | **33 ms** throttle | ~30 msg/sec |
| Experience mode switch | Debounce 200 ms | Triggers simulation restart |
| Image upload | No retry until `maskChanged` received | One upload at a time |
| Max concurrent WebSocket clients | **Not enforced in code** — suggest 4 simultaneous for stability |
| `paramChanged` broadcast frequency | Every frame for any changed key | At 60 fps, expect up to 60 msg/sec if a param is changing continuously |

---

## 16. Development Mock Data

Use the following as static mock data when the OF app is not running.

### `paramSchema` mock

```json
{
  "type": "paramSchema",
  "params": [
    {
      "id": "global.brightness",
      "label": "Brightness",
      "type": "float",
      "min": 0.45,
      "max": 1.75,
      "step": 0.01,
      "value": 1.0,
      "group": "Global"
    },
    {
      "id": "experienceMode",
      "label": "Experience Mode",
      "type": "enum",
      "options": ["water", "fire", "tron", "pacman", "ant", "ink"],
      "value": "water",
      "group": "Global"
    },
    {
      "id": "app.imageFit",
      "label": "Image Fit",
      "type": "bool",
      "value": false,
      "group": "Global"
    },
    {
      "id": "ui.showGui",
      "label": "Show GUI",
      "type": "bool",
      "value": false,
      "group": "Global"
    },
    {
      "id": "ui.showDebug",
      "label": "Show Debug Panel",
      "type": "bool",
      "value": false,
      "group": "Global"
    },
    {
      "id": "layers.showMask",
      "label": "Show Mask",
      "type": "bool",
      "value": true,
      "group": "Global"
    },
    {
      "id": "layers.maskOpacity",
      "label": "Mask Opacity",
      "type": "float",
      "min": 0.0,
      "max": 1.0,
      "step": 0.01,
      "value": 1.0,
      "group": "Global"
    },
    {
      "id": "layers.invertMask",
      "label": "Invert Mask",
      "type": "bool",
      "value": false,
      "group": "Global"
    },
    {
      "id": "layers.showParticles",
      "label": "Show Particles",
      "type": "bool",
      "value": true,
      "group": "Global"
    },
    {
      "id": "layers.showWetness",
      "label": "Show Wetness",
      "type": "bool",
      "value": true,
      "group": "Global",
      "modes": ["water"]
    },
    {
      "id": "layers.showWaterField",
      "label": "Show Water Field",
      "type": "bool",
      "value": true,
      "group": "Global",
      "modes": ["water"]
    },
    {
      "id": "layers.showCalibration",
      "label": "Show Calibration",
      "type": "bool",
      "value": true,
      "group": "Global"
    },
    {
      "id": "layers.showSpawnSources",
      "label": "Show Spawn Sources",
      "type": "bool",
      "value": true,
      "group": "Global",
      "modes": ["water", "fire"]
    }
  ]
}
```

### `state` mock

```json
{
  "type": "state",
  "values": {
    "global.brightness": 1.0,
    "experienceMode": "water",
    "app.imageFit": false,
    "ui.showGui": false,
    "ui.showDebug": false,
    "layers.showMask": true,
    "layers.maskOpacity": 1.0,
    "layers.invertMask": false,
    "layers.showParticles": true,
    "layers.showWetness": true,
    "layers.showWaterField": true,
    "layers.showCalibration": true,
    "layers.showSpawnSources": true
  }
}
```

### Full planned state mock (for future-state UI development)

```json
{
  "type": "fullState",
  "mode": "water",
  "preset": null,
  "fps": 60.0,
  "simWidth": 640,
  "simHeight": 360,
  "projection": {
    "corners": [
      { "x": 0.02, "y": 0.01 },
      { "x": 0.97, "y": 0.02 },
      { "x": 0.98, "y": 0.99 },
      { "x": 0.01, "y": 0.98 }
    ],
    "calibrationEnabled": false
  },
  "mask": {
    "id": "current",
    "name": "fireplace_mask.png",
    "width": 1024,
    "height": 1024,
    "imageUrl": "/api/mask/current.png?v=0",
    "source": "default"
  },
  "modes": [
    { "id": "water",  "label": "Water",             "enabled": true },
    { "id": "fire",   "label": "Fire",               "enabled": true },
    { "id": "tron",   "label": "Tron",               "enabled": true },
    { "id": "pacman", "label": "Pacman (Auto)",       "enabled": true },
    { "id": "ant",    "label": "Ant / Slime",         "enabled": true },
    { "id": "rd",     "label": "Reaction Diffusion",  "enabled": true },
    { "id": "ink",    "label": "Ink / Watercolor",    "enabled": true }
  ],
  "presets": [
    {
      "id": "fire_soft_embers",
      "label": "Soft Embers",
      "description": "Gentle upward ember flow",
      "mode": "fire",
      "tags": ["fire", "pi-safe"],
      "piSafe": true
    },
    {
      "id": "water_default",
      "label": "Default Water",
      "description": "Standard waterfall droplets",
      "mode": "water",
      "tags": ["water"],
      "piSafe": true
    }
  ],
  "values": {
    "global.brightness": 1.0,
    "water.particleSize": 3.5,
    "experienceMode": "water",
    "ui.showGui": true,
    "ui.showDebug": true
  }
}
```

---

## 17. Known Missing Pieces / TODOs

### WebSocket Protocol

- [x] `getParamSchema` message handled
- [x] `getState` message handled
- [x] `setParam` message handled (float, bool, enum)
- [x] `paramSchema` sent on connect and on demand
- [x] `state` sent on connect and on demand
- [x] `paramChanged` broadcast on any change
- [x] `error` returned for unknown type / unknown param / bad value
- [ ] `requestId` field supported in client messages
- [ ] `ack` response pattern implemented
- [ ] `setMode` convenience message
- [ ] `loadPreset` message
- [ ] `setProjectionCorner` message
- [ ] `setProjectionCorners` message
- [ ] `saveProjection` message
- [ ] `resetProjection` message
- [ ] `setProjectionCalibration` message
- [ ] `setProjectionGrid` message
- [ ] `modeChanged` broadcast
- [ ] `presetChanged` broadcast
- [ ] `projectionChanged` broadcast
- [ ] `maskChanged` broadcast
- [ ] `maskProcessing` status message
- [ ] `fullState` / extended state snapshot (projection, mask, modes, presets)

### Parameter Exposure

- [x] `global.brightness` web-exposed
- [x] `water.particleSize` web-exposed
- [x] `experienceMode` web-exposed
- [x] `ui.showGui` web-exposed
- [x] `ui.showDebug` web-exposed
- [ ] Full water parameter group exposed (~35 params)
- [ ] Render / polish group exposed (~6 params)
- [ ] Tron group exposed (~12 params)
- [ ] Pacman group exposed (~29 params)
- [ ] Reaction Diffusion group exposed (~48 params)
- [ ] Fire group exposed (~12 params)
- [ ] Ant group exposed (~11 params)
- [ ] Ink group exposed (~19 params)
- [ ] Layers group exposed (~7 params)

### HTTP Endpoints

- [ ] `POST /api/mask/upload` endpoint implemented
- [ ] `GET /api/mask/current.png` endpoint implemented (mask served over HTTP)
- [ ] CORS headers added (for dev server cross-origin access)
- [ ] `index.html` fallback for unknown routes (SPA deep-link support)

### Projection

- [ ] Projection corners readable from WebSocket state
- [ ] Projection corners writable via WebSocket
- [ ] Projection save/reset via WebSocket

### Presets

- [ ] Preset list included in state snapshot
- [ ] Preset loading via WebSocket

### Mask Processing

- [ ] `maskProcessing` status messages
- [ ] Derived map rebuild observable via WebSocket

### Static Serving

- [x] `bin/data/web/` served at `/` by CivetWeb
- [x] `index.html` served for `/`
- [ ] 404 → `index.html` fallback for SPA routing
- [ ] Cache-Control headers for `index.html`

---

*This document is the authoritative source of truth for the OF ↔ Frontend API. Frontend agents should build against the **implemented** sections and use mock data for the `NOT IMPLEMENTED YET` sections. File an issue or update this document when the OF side implements a new piece.*
