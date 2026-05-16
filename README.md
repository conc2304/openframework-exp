# FireplaceWaterfall

Realtime generative projection study in **openFrameworks** (macOS dev, **Rock Pi 4B / RK3399** deployment target). A greyscale mask image defines stone/grout geometry; all simulations run constrained to the traversable channels. A browser-based web UI — served by the app itself — provides real-time parameter control over WebSocket and HTTP.

---

## Table of Contents

1. [Architecture Overview](#architecture-overview)
2. [Module Map](#module-map)
3. [Data Flow](#data-flow)
4. [How to Add a Feature](#how-to-add-a-feature)
5. [Web GUI Parameters — Deep Dive](#web-gui-parameters--deep-dive)
6. [Experience Modes](#experience-modes)
7. [Key Files Quick Reference](#key-files-quick-reference)
8. [Build](#build)

---

## Architecture Overview

```text
Browser (SPA at bin/data/web/)
    │  WebSocket + HTTP  (port 8080)
    ▼
WebControlServer          ← CivetWeb, runs its own thread pool
    │  ControlRouter::setFloat/Int/Bool(key, value, ControlSource::WebSocket)
    ▼
ControlRouter             ← per-frame dirty-flag hub; single source of truth
    │  state() snapshot — plain ControlState struct
    ▼
ofApp::update()           ← main thread, dispatches to all subsystems
    ├─► ParticleSystem / WaterField / WetnessBuffer
    ├─► ExperienceModes (Tron, Fire, Pacman, Ant, Ink)
    └─► ImageMapProcessor (on parameter change)

ofApp::draw()
    └─► WaterRenderer + GlowCompositor → projected screen
```

`ofApp` is the single orchestrator. Every subsystem is a direct member of `ofApp`; no module owns another. Simulation subsystems receive plain C++ structs — they never read `ofParameter` objects or touch the GUI directly.

---

## Module Map

| Directory | Purpose | README |
|-----------|---------|--------|
| `src/Core` | Shared constants, enums, sim↔screen coordinate helpers | [Core/README.md](src/Core/README.md) |
| `src/Controls` | ofxGui panel, parameter routing/clamping, presets | [Controls/README.md](src/Controls/README.md) |
| `src/WebControl` | Embedded HTTP + WebSocket server; parameter binding table for the web UI | [WebControl/README.md](src/WebControl/README.md) |
| `src/ImageMaps` | Mask image loading and all derived maps (collision, grout attraction, boundary normals, spawn channels) | [ImageMaps/README.md](src/ImageMaps/README.md) |
| `src/Simulation` | Particle physics, wetness accumulation buffer, water-field hydraulics, color system | [Simulation/README.md](src/Simulation/README.md) |
| `src/Modes` | Swappable experience simulations: Tron, Fire, Pacman, Ant, Ink | [Modes/README.md](src/Modes/README.md) |
| `src/Navigation` | Mask-aware steering engine for autonomous agents | [Navigation/README.md](src/Navigation/README.md) |
| `src/Render` | Scene compositor (`WaterRenderer`) and GPU glow post-process (`GlowCompositor`) | [Render/README.md](src/Render/README.md) |
| `src/SpawnConfig` | Thread-safe CRUD persistence for named custom spawn regions | [SpawnConfig/README.md](src/SpawnConfig/README.md) |
| `src/Calibration` | Four-corner projector alignment quad persisted to `calibration.json` | [Calibration/README.md](src/Calibration/README.md) |

---

## Data Flow

### Per-frame parameter flow

```text
ofxGui panel (user drags slider)   OR   WebControlServer (browser setParam)
         │                                        │
         │  syncStateFromPanelTrackingChanges()   │  ControlRouter::setFloat(key, val, WebSocket)
         └─────────────────┬──────────────────────┘
                           ▼
                   ControlRouter::state()   ←  plain ControlState struct, refreshed once per frame
                           │
          ┌────────────────┼────────────────────┐
          ▼                ▼                    ▼
   ParticleTunables   WaterFieldParams     ModeParams
          │                │                    │
   ParticleSystem    WaterField/Wetness    ActiveMode::setParams()
```

### Web parameter write path

```text
Browser: { type: "setParam", id: "water.gravity", value: 0.12 }
    │  WebSocket frame  (CivetWeb worker thread)
    ▼
WebControlServer::handleInbound()
    │  find WebParamBinding by publicId
    │
    ▼  binding.apply(value)
ControlRouter::setFloat("water.gravity", 0.12, ControlSource::WebSocket)
    │  clamps, updates ofParameter, records in changedThisFrame_
    ▼
ofApp::update() — next frame
    │  ControlRouter::state() now reflects new gravity
    ▼
ParticleSystem::update(maps, tunables, ...)   ← sees new gravity value

    ALSO same frame:
WebControlServer::emitParamChangedForChangedRouterKeys()
    └─ broadcasts { type:"paramChanged", id:"water.gravity", value:0.12 }
       to all other connected browser clients
```

### Mask reload path

```text
Browser POST /api/mask/upload  (or /api/masks/:id/activate)
    │  CivetWeb HTTP handler
    ▼
WebControlServer enqueues pendingMaskReload_   ← HTTP thread; never touches sim state
    │
    │  next WebControlServer::update() tick  (main thread)
    ▼
ofApp::reloadAssets() callback
    ├─ ImageMapProcessor::reload() + processDerivedMaps()
    ├─ rebuildSpawnChannels()
    └─ ParticleSystem::setSpawnChannels()
```

---

## How to Add a Feature

### New simulation parameter (exposed to web UI)

Four files always change together:

**1. `src/Controls/ControlKeys.h`** — add a stable string key:
```cpp
inline constexpr char kWaterMyParam[] = "water.myParam";
```

**2. `src/Controls/ControlPanel.h/.cpp`** — add an `ofParameter<float>` to the matching group and register it in `rebuildGui()`.

**3. `src/Controls/ControlState.h`** — add a field with a default:
```cpp
float waterMyParam = 1.0f;
```

**4. `src/WebControl/WebParamBindings.cpp`** — add a binding in `makeMvpWebBindings()`:
```cpp
addFloat("water.myParam", ControlKeys::kWaterMyParam,
         "My Param Label", 0.f, 10.f, 0.1f, "Water", {"water"});
// optionally follow with: out.back().uiManifest = { ... };
```

The browser receives the new parameter in its `paramSchema` message on next connect and can render a slider automatically. See [Web GUI Parameters — Deep Dive](#web-gui-parameters--deep-dive) for the full schema format.

### New experience mode

1. Add a value to `ExperienceMode` enum in `src/Core/AppTypes.h`.
2. Subclass `ExperienceModeSystem` in `src/Modes/`.
3. Add the mode to `webExperienceModeFromString` / `webExperienceModeToString` in `src/WebControl/WebParamBindings.cpp`.
4. Add a mode instance and wire `setup`, `setMaps`, `setParams`, `update`, `drawWithGain` in `ofApp.h/.cpp`.
5. Add mode-specific `ControlKeys` constants, `ControlState` fields, `ControlPanel` params, and a `WebParamBindings` entry with `modes: {"mymode"}`.

### New HTTP endpoint

Add a `CivetHandler` subclass in `WebControlServer.cpp` and register it in `setup()`. If the handler needs to mutate simulation state, enqueue the intent into a mutex-protected pending field and drain it in `WebControlServer::update()` on the main thread — CivetWeb worker threads must never touch `ControlRouter` or simulation objects directly.

---

## Web GUI Parameters — Deep Dive

This is the most important integration point. The browser derives its **entire UI** from a schema the server pushes on WebSocket connection — no parameter definitions live in the frontend code.

### The Binding Table

All parameter definitions live in one file:

**`src/WebControl/WebParamBindings.cpp`** → `makeMvpWebBindings()`

Each parameter is a `WebParamBinding` (declared in `src/WebControl/WebParamBindings.h`):

```cpp
struct WebParamBinding {
    std::string publicId;   // stable API key the browser uses:  "water.gravity"
    std::string routerKey;  // internal ControlKeys constant:    "water.gravity"
    WebParamType type;      // Float | Int | Bool | EnumString | Gradient

    ofJson schema;          // sent to browser: type, min, max, step, group, modes
    ofJson uiManifest;      // optional: SPA drawer placement and control metadata

    std::function<void(const ofJson &)> apply;  // browser value → ControlRouter
    std::function<ofJson()>             read;   // ControlRouter value → browser JSON
};
```

`publicId` and `routerKey` are almost always the same string, but they are kept separate so the public API can be renamed without touching internal key lookups.

### schema fields

The `schema` JSON is included in the `paramSchema` message every client receives on connect:

| Field | Type | Purpose |
|-------|------|---------|
| `id` | string | Stable parameter identifier — matches `publicId` |
| `type` | string | `"float"`, `"int"`, `"bool"`, `"enum"`, `"gradient"` |
| `label` | string | Human-readable name |
| `min` / `max` / `step` | number | Numeric range |
| `options` | array | For `enum`: `[{label, value}]` |
| `group` | string | ofxGui panel group name |
| `modes` | array | Experience mode names this param applies to; `[]` = always visible |
| `value` | any | Filled in at send time by `buildParamSchemaMessage()` |

### uiManifest fields

`uiManifest` is optional. When present it is sent in the `settingsManifest` message so the SPA knows how to render and place the control:

| Field | Purpose |
|-------|---------|
| `placement` | `"globalDrawer"`, `"modeDrawer"`, or `"hidden"` |
| `category` / `categoryLabel` / `categoryOrder` | Groups controls within a drawer |
| `order` | Sort order within a category |
| `control` | Widget type: `"number"`, `"boolean"`, `"select"`, `"gradient"` |
| `layout` | `"full"` (full-width row) or `"compact"` |
| `advanced` | `true` → hidden behind an advanced toggle |
| `defaultValue` | Displayed as a reset target in the UI |
| `summary` | Summary-bar appearance: `{include, order, format}` |

### Adding a New Parameter

**Minimal — scalar, no SPA drawer metadata:**

```cpp
// WebParamBindings.cpp, inside makeMvpWebBindings()
addFloat("fire.myIntensity", ControlKeys::kFireMyIntensity,
         "My Intensity", 0.f, 5.f, 0.05f, "Fire", {"fire"});
```

**With SPA placement (recommended for anything operator-facing):**

```cpp
addFloat("fire.myIntensity", ControlKeys::kFireMyIntensity,
         "My Intensity", 0.f, 5.f, 0.05f, "Fire", {"fire"});
out.back().uiManifest = {
    {"id", "fire.myIntensity"},
    {"path", "fire.myIntensity"},
    {"scope", "mode"},
    {"label", "My Intensity"},
    {"category", "physics"},
    {"categoryLabel", "Physics"},
    {"categoryOrder", 30},
    {"order", 10},
    {"control", "number"},
    {"layout", "full"},
    {"min", 0.f}, {"max", 5.f}, {"step", 0.05f},
    {"defaultValue", 1.0f},
    {"placement", "modeDrawer"}
};
```

`out.back()` is always the binding just added — safe to inline after any `addFloat` / `addInt` / `addBool` call.

### Gradient Parameters

Gradient parameters (colour ramps) bypass `ControlRouter` because the router only handles scalars. They are stored as raw `ofJson` arrays directly on `ControlPanel` fields:

```cpp
WebParamBinding b;
b.publicId  = "water.color.spawnGradient";
b.routerKey = "";                     // no router key
b.type      = WebParamType::Gradient;
b.schema    = { {"id", "water.color.spawnGradient"}, {"type", "gradient"}, ... };
b.read  = [panel]() -> ofJson { return panel->pColorSpawnGradient; };
b.apply = [panel](const ofJson & v)  { panel->pColorSpawnGradient = v; };
out.push_back(std::move(b));
```

`PresetManager` also writes gradient fields directly to `ControlPanel` for the same reason.

### WebSocket Protocol

**On connect, the server pushes two messages:**

- **`paramSchema`** — full parameter list with current values, current mode, projection corners, and active preset.
- **`settingsManifest`** — `uiManifest` objects for SPA drawer construction.

**Client → Server (key types):**

| `type` | Payload | Effect |
|--------|---------|--------|
| `setParam` | `{id, value, requestId?}` | Sets one parameter via `binding.apply()` |
| `patchSettings` | `{params: [{id, value}]}` | Batched multi-param update |
| `setMode` | `{mode: "fire"}` | Changes experience mode |
| `loadPreset` | `{presetId}` | Applies preset, triggers simulation restart |
| `resetSimulation` | — | Calls `ofApp::restartSimulation()` |
| `setProjectionCorner` | `{index, x, y}` | Moves one warp corner |

**Server → Client (key types):**

| `type` | When |
|--------|------|
| `paramChanged` | Every frame for each parameter that changed (any source) |
| `fullState` | After preset load, mode change, or simulation reset |
| `maskChanged` | After a new mask is uploaded and processed |
| `simulationReset` | After `restartSimulation()` completes |

Responses include `"ack"` with the original `requestId` for reliable request/response pairing.

---

## Experience Modes

| Mode | Class | Description |
|------|-------|-------------|
| **Water** | `ofApp` (direct) | CPU particle physics with grout-channel capture, `WetnessBuffer` trail accumulation, `WaterField` hydraulics |
| **Tron** | `TronMode` | Arc-sweep steered agents depositing brightness onto a downsampled trail buffer |
| **Fire** | `FireMode` | Upward-biased ember particles spawned from bottom grout edges |
| **Pacman** | `PacmanMode` | Pellet-eating agent with `MaskNavigator` steering + Scatter/Chase ghost state machine |
| **Ant** | `AntMode` | Slime-mold pheromone field with `MaskNavigator`-steered agents |
| **Ink** | `InkMode` | Downsampled scalar pigment field with grout-biased weighted diffusion |

All modes share the lifecycle: `setup()` → `setMaps(&imageMaps)` → per-frame `setParams(params)` + `update(dt)` + `drawWithGain(rect, gain)`. The `drawWithGain` two-pass pattern feeds the `GlowCompositor` (reduced gain) then the primary layer (full gain).

---

## Key Files Quick Reference

| Task | File(s) |
|------|---------|
| Add / rename a web-exposed parameter | `src/Controls/ControlKeys.h`, `src/Controls/ControlPanel.h/.cpp`, `src/Controls/ControlState.h`, `src/WebControl/WebParamBindings.cpp` |
| Change what the SPA renders for a param | `src/WebControl/WebParamBindings.cpp` — `uiManifest` on the matching binding |
| Add a new experience mode | `src/Core/AppTypes.h`, `src/Modes/` (new class), `src/ofApp.h/.cpp`, `src/WebControl/WebParamBindings.cpp` |
| Change particle physics | `src/Simulation/ParticleSystem.cpp`, tunables in `src/Controls/ControlState.h` |
| Change mask processing / derived maps | `src/ImageMaps/ImageMapProcessor.cpp` |
| Add an HTTP endpoint | `src/WebControl/WebControlServer.cpp` |
| Change projection / calibration | `src/Calibration/CalibrationMapper.h/.cpp`, `ProjectionMapper.h/.cpp` |
| Change glow or render pipeline | `src/Render/GlowCompositor.cpp`, `src/Render/WaterRenderer.cpp` |
| Change simulation grid size or particle cap | `src/Core/AppConfig.h` |

---

## Build

```bash
# macOS
make Release -j4
make RunRelease
```

Or open `FireplaceWaterfall.xcodeproj` in Xcode and build the **FireplaceWaterfall** target.

After adding or renaming source files, refresh with the **openFrameworks projectGenerator** if Xcode doesn't pick up new files.

**Addons:** `ofxGui` only (see `addons.make`).

**Keys:** `d` debug overlay · `1` Debug · `2` Simulation · `3` Calibration · `f` fullscreen · `r` restart simulation · `shift+r` reload assets from disk.
