# FireplaceWaterfall

Realtime generative projection study in **openFrameworks** (macOS dev, **Rock Pi 4B / RK3399** deployment target). The piece will route a Plinko-style water simulation across a fireplace mask: white pixels are stone, black pixels are grout channels.

This repository folder is an **oF 0.12.x** app under `apps/myApps/FireplaceWaterfall`.

## Current state (Agent A skeleton)

- Modular layout: `Core`, `ImageMaps`, `Simulation`, `Render`, `Controls`, `Calibration`
- **Fixed simulation resolution** `640 x 360` (`AppConfig::SIM_WIDTH` / `SIM_HEIGHT`): particle pool, wetness FBO input size, and stub collision/grout grids use this space, not the window size.
- **Coordinate spaces:** simulation pixels are a fixed grid; the window and the letterboxed/fullscreen **mask draw rectangle** can differ. Use `ImageMapProcessor::fittedImageRect()` plus `SimScreenCoords::simToScreen` / `screenToSim` to convert between sim and screen.
- Loads `bin/data/images/fireplace_mask.png` when present; **safe if missing**
- **ofxGui** control panel; debug overlay (FPS, window + sim size, mode, mask, layers, preset)
- **Layer toggles** (panel + overlay): show mask, particles, wetness, calibration overlay (defaults on for development).
- **Keys:** `d` debug overlay · `1` Debug · `2` Simulation · `3` Calibration · `f` fullscreen · **`r` restart simulation** (clears particles, water, wetness, Tron/Pacman agents; keeps GUI and current preset parameters) · **`shift+r` reload from disk** (mask, presets JSON, calibration, reallocate sim buffers) — see console for messages.
- Stub classes wired for future phases (no full water physics yet)

## Build (macOS)

From this directory:

```bash
make Release -j4
make RunRelease
```

Or open `FireplaceWaterfall.xcodeproj` in Xcode and build the **FireplaceWaterfall** target.

After adding or renaming source files, refresh the IDE project with the **openFrameworks projectGenerator** (same path as your oF install) if Xcode does not see new files.

## Addons

- `ofxGui` only (listed in `addons.make`)

## Assets

See `bin/data/README_ASSETS.md`.

## Control architecture

Tunable simulation and presentation values flow through **`ControlRouter`** (`src/Controls/ControlRouter.h`):

- **`ControlState`** holds the latest clamped values. Gameplay and rendering should read **`controlRouter.state()`** (or `getFloat` / `getInt` / `getBool` by string key) instead of reading `ControlPanel` directly when a property is routed.
- **Stable keys** live in `ControlKeys.h` (e.g. `water.particleSize`, `render.globalBrightness`). JSON presets use *different* field names in some cases; **`PresetManager`** maps JSON keys to router keys and keeps existing preset files compatible.
- **GUI**: `ofParameter` widgets remain the visible editor. Each frame, `syncStateFromPanelTrackingChanges()` copies the panel into `ControlState` and records which keys changed, so sliders do not need dozens of individual listeners.
- **Presets**: `PresetManager::applyJsonToControlPanel` applies numbers and booleans through `setFloat` / `setInt` / `setBool` with `ControlSource::Preset`, which updates both `ControlState` and the bound `ofParameter` under a sync guard (no feedback loops).
- **Future OSC / MIDI / WebSocket**: call the same `setFloat` / `setInt` / `setBool` with the appropriate `ControlSource` enum value after parsing messages.

**Adding a new routed property:** add a `ControlKeys` string, a field in `ControlState`, extend `pullStateFromPanel` and `syncStateFromPanelTrackingChanges`, add a branch in `set*` / `get*`, wire the `ofParameter` in `ControlPanel`, and map the preset JSON key in `PresetManager` if the value should load from presets.

**Diagnostics:** the debug overlay (`d`) shows whether the router is active, how many keys are routed, and how many keys changed in the current frame. Optional verbose routing logs: `controlRouter.setDebugLogRouterChanges(true)` from code (off by default).

**Not routed (by design):** accordion section toggles (`showAppSection`, etc.) stay GUI-only. **`tron.turnChance`**, **`pacman.chaserRadius`**, and **`pacman.respawnDelay`** are not present as `ofParameter`s in this app yet. Full RGB color pickers are not routed as structured colors (the water cyan mix and Pacman eater warmth floats are routed as `render.waterCyanMix` and `render.pacmanEaterWarmth`).

## Plan

High-level phases and checkboxes live in `fireplace_waterfall_plan.md` at the **openFrameworks release root** (alongside this app).
