# src/Controls

## Overview

This directory implements the runtime parameter system for the application. It provides an ofxGui control panel, a central routing/clamping layer, stable string-keyed constants, a plain-data state snapshot, and a JSON preset manager. Together these decouple the GUI surface from the rest of the codebase: simulation and mode systems read only from `ControlState`, never directly from ofParameters.

## Files

- **ControlKeys.h** — Namespace of `inline constexpr char[]` string keys (e.g. `"water.spawnRate"`) used as the stable addressing layer between GUI, presets, web API, and future OSC/MIDI; defines `kRoutedKeyCount` for diagnostics.
- **ControlState.h** — Plain-data struct holding one field per routed parameter, with defaults matching the panel. Simulation and mode systems read from `ControlRouter::state()` rather than touching ofParameters directly.
- **ControlPanel.h / ControlPanel.cpp** — ofxGui surface (`ofxPanel`) with one `ofParameter<T>` per tunable. Sections are accordion-style (toggled visibility). The active `ExperienceMode` determines which parameter groups are visible at rebuild time. Preset navigation buttons (Next/Prev) delegate to `PresetManager`.
- **ControlRouter.h / ControlRouter.cpp** — Central clamp-and-change-tracking hub. On each frame, `syncStateFromPanelTrackingChanges()` detects direct ofParameter mutations (e.g. from the GUI) and mirrors them into `ControlState`. External code (web API, presets, keyboard) writes through `setFloat`/`setInt`/`setBool(key, value, source)`, which clamp to parameter ranges, update the ofParameter, and record changed keys in `changedThisFrame_`. `hasChanged(key)` / `changedKeys()` let callers react efficiently.
- **PresetManager.h / PresetManager.cpp** — Loads JSON preset files from `bin/data/presets/` (sorted alphabetically). Applying a preset calls `ControlRouter::setFloat/Int/Bool` for scalar fields and writes gradient arrays directly to `ControlPanel` members (bypassing the router). Supports `selectNext`, `selectPrevious`, `loadPreset(id)`, and `getPresetMetadata(modeFilter)`. A `onPresetSelected` callback triggers `ofApp::restartSimulation()`.

## Key Concepts

**ControlState** is a write-once-per-frame snapshot. Consumers call `controlRouter.state()` and read plain fields — no ofParameter observers, no GUI coupling.

**ControlSource** enum (`Gui`, `Preset`, `Keyboard`, `Osc`, `Midi`, `WebSocket`, `Internal`) is passed to every router write for logging and future filtering.

**Change tracking** is per-frame: `ControlRouter::beginFrame()` clears `changedThisFrame_`; then `syncStateFromPanelTrackingChanges()` detects any panel mutations; then simulation systems call `hasChanged(key)` to skip redundant recomputations (e.g. rebuilding spawn channels only when `kWaterSpawnBandHeight` changes).

**Gradient fields** (`pColorSpawnGradient`, etc.) are raw `ofJson` arrays on `ControlPanel` — they are not addressable by key and bypass the router entirely; both the preset manager and the web API write to them directly.

**Accordion GUI** — `ControlPanel::rebuildGui()` clears and repopulates `ofxPanel` on every section-toggle or experience-mode change. Mode-specific groups (Tron, Pacman, Fire, Ant, Ink, Color) are only added when the corresponding `ExperienceMode` is active.

## Integration

**ofApp** owns `ControlPanel gui`, `ControlRouter controlRouter`, and `PresetManager presets`. Setup order: `gui.setup(presets)` → `presets.setControlPanel(&gui)` → `controlRouter.setup(gui)` → `presets.setControlRouter(&controlRouter)`.

Every `ofApp::update()` frame: `controlRouter.beginFrame()` then `controlRouter.syncStateFromPanelTrackingChanges()`. The resulting `controlRouter.state()` is destructured into `ParticleTunables`, `WetnessSimParams`, `WaterFieldParams`, etc. and passed to `ParticleSystem`, `WetnessBuffer`, `WaterField`, and mode classes.

**WebControlServer** holds a pointer to `ControlRouter` and calls `setFloat`/`setInt`/`setBool` with `ControlSource::WebSocket`; it also calls `controlRouter.changedKeys()` each frame to push parameter-change events to connected clients.

**Modes** (TronMode, PacmanMode, FireMode, AntMode, InkMode) receive their tunables by value each frame from `ofApp`, which reads them out of `ControlState` — modes have no direct dependency on this module.

**PresetManager** triggers `ofApp::restartSimulation()` (via the registered callback) after applying a preset, so simulation buffers reset to a clean state with the new parameters.
