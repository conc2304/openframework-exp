# Core

## Overview

`src/Core` provides the shared, dependency-free foundation that every other module in the project builds on. It defines the fixed simulation coordinate system, global tunables, cross-cutting enumerations, and the application version strings — all as header-only or minimal-linkage units so they can be included anywhere without circular dependencies.

## Files

- **AppConfig.h / AppConfig.cpp** — Static configuration class: fixed simulation grid dimensions (`SIM_WIDTH = 640`, `SIM_HEIGHT = 360`), particle pool hard cap (`MAX_PARTICLES = 4096`), and session-constant file paths (mask image, presets directory, calibration file) and downsample factors for the wetness and water-field grids.
- **AppTypes.h** — Header-only collection of shared enumerations: `AppMode` (Debug / Simulation / Calibration), `ImageFitMode` (Centered / FullScreen), `MapDebugView` (cycling visualisation modes for derived simulation maps), and the spawn-region data structures (`SpawnChannel`, `SpawnRegion`, `SpawnConfig`, `CachedSpawnRegion`).
- **AppVersion.h** — Macro definitions for `APP_VERSION` and `FRONTEND_VERSION` version strings, logged at startup and available for HTTP responses.
- **SimScreenCoords.h** — Header-only namespace with `simToScreen` and `screenToSim` inline functions that convert between the fixed 640x360 simulation pixel space and the variable on-screen rectangle where the mask image is letterboxed or stretched.
- **ExperienceMode (AppTypes.h)** — The `ExperienceMode` enum (`Water`, `Tron`, `PacmanAuto`, `PacmanPlayer`, `Fire`, `Ant`, `Ink`) together with `experienceModeLabel` and `cycleExperienceMode` helpers.

## Key Concepts

**Fixed simulation grid.** The simulation always operates in a 640x360 integer pixel space regardless of window size. `AppConfig::SIM_WIDTH` / `SIM_HEIGHT` are the single source of truth for this; all simulation buffers (collision, grout, wetness, water field, particle positions) are sized against these constants.

**Sim-to-screen mapping.** Because the window can be resized or the mask image letterboxed, `SimScreenCoords` translates between sim-space positions and actual screen pixels using the fitted image rectangle. Both directions are needed: spawning uses screen input converted to sim space; debug overlays draw sim-space points as screen coordinates.

**ExperienceMode.** The app hosts multiple distinct visual experiences (water particle flow, Tron light-cycles, Pac-Man, fire, ant colony, ink diffusion) that share the same mask/calibration environment. `ExperienceMode` is the single discriminator that drives the `update` / `draw` dispatch in `ofApp` and is surfaced through the GUI, keyboard shortcuts, and the web control API.

**Spawn data structures.** `SpawnChannel`, `SpawnRegion`, `SpawnConfig`, and `CachedSpawnRegion` describe where particles may originate: channels are horizontal x-ranges found by scanning the grout mask; regions are rectangular search windows in sim space; configs group regions with a name and a flag to also use the default top-band scan.

**AppMode.** Orthogonal to `ExperienceMode`, `AppMode` toggles Debug / Simulation / Calibration behaviour (e.g. pausing simulation updates, enabling the projection calibration overlay).

## Integration

`ofApp` includes all four Core headers directly and holds `AppTypes::AppMode`, `AppTypes::MapDebugView`, and `ExperienceMode` as member fields. `AppConfig` constants are passed into every simulation buffer setup call (`wetness.setup`, `water.setup`, `collisionField.setup`, etc.) and are echoed in the debug overlay. `SimScreenCoords::simToScreen` is called in `ofApp::drawScene` to render spawn-channel tick marks and in `drawDebugOverlay` to display the sim-space centre point in screen coordinates. `AppVersion` macros are logged at startup via `ofLogNotice`. All other modules — `Simulation`, `Controls`, `WebControl`, `Render`, `Modes`, `ImageMaps` — depend on `AppConfig` and `AppTypes` but not on each other through Core, keeping the dependency graph acyclic.
