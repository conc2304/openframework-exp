# src/Modes

## Overview

This directory implements the visual "experience" modes that run inside the grout/tile environment. Each mode is a self-contained simulation that renders into a fitted screen rectangle, constrained to traversable (grout) pixels derived from the image map. Only one mode is active at a time; `Water` is implemented directly in `ofApp` and is not represented here.

## Files

- **ExperienceModeSystem.h** — Abstract base class defining the `setup / reset / update / draw / drawDebug` lifecycle interface for all modes. `isPlaceholder()` signals that a subclass is not yet fully implemented.
- **AntMode.h / AntMode.cpp** — Slime-mold simulation: up to 256 agents deposit and follow a pheromone field (decay + diffuse each frame), steered through grout via `MaskNavigator`. Stuck agents attempt axis-slide, circle-search, spiral recovery, then respawn.
- **FireMode.h / FireMode.cpp** — Ember particle system (up to 2048 particles) spawned from bottom-edge grout openings, rising with turbulence and drift. Wall collisions attempt axis-slide then a ranked set of upward-biased redirect directions; persistently stuck embers deactivate.
- **InkMode.h / InkMode.cpp** — Scalar pigment field on a 4x-downsampled grid. Drifting source points emit pigment each frame; a weighted diffusion step biases spread along grout cells and suppresses bleed into stone. Rendered as a tinted `ofFloatImage` with configurable opacity and gamma.
- **PacmanMode.h / PacmanMode.cpp** — Autonomous pellet-eating agent (`PacmanAuto`) with optional ghost chasers, or a lightweight player placeholder (`PacmanPlayer`). The eater navigates via `MaskNavigator`, collects pellets placed on a coarse grid, wraps at edge tunnels, and respawns on capture or wave clear. Ghost agents run an independent Scatter/Chase/Cooldown state machine.
- **TronMode.h / TronMode.cpp** — Multi-agent light-cycle tracer (up to 600 agents). Each agent deposits brightness onto a 4x-downsampled trail buffer each tick, steers via scored arc-sweep over the grout attraction gradient, and respawns on boundary exit or full blockage. Trail buffer is uploaded to an `ofFloatImage` and drawn additively with a separate head glow pass.

## Key Concepts

**`ExperienceModeSystem` interface**
All concrete modes inherit from this class. `ofApp` calls `setup()` once, `setMaps()` when image assets reload, `setParams()` each update frame (params are read from the GUI/control state), `update(dt)` every tick, and `drawWithGain(fittedRect, brightnessGain)` during the render pass. `draw()` is a thin wrapper that forwards to `drawWithGain` with gain = 1.

**Sim-space coordinate system**
Modes operate in a fixed simulation grid (`AppConfig::SIM_WIDTH × AppConfig::SIM_HEIGHT`). `SimScreenCoords::simToScreen(imgRect, simPos)` maps agent positions to the fitted screen rectangle at draw time, making each mode independent of display resolution.

**Grout constraint**
All modes query `ImageMapProcessor::getGroutMask()` (or go through `MaskNavigator`) to determine traversable pixels. When no map is loaded, every pixel is treated as grout so the simulation runs unconstrained.

**`MaskNavigator` / `ChannelAgent`** (used by Ant, Pacman)
`MaskNavigator::steer()` performs a scored arc-sweep over candidate directions and returns the best traversable heading. `ChannelAgent` is a minimal position + direction + state struct shared across modes that use the navigator.

**Params structs**
Every mode exposes a nested `Params` struct (plain data, copyable). `ofApp` constructs a fresh `Params` from the GUI control-state each frame and calls `setParams()`, keeping the modes decoupled from the UI layer.

**`drawWithGain`**
The draw entry point accepts a `brightnessGain` scalar that `ofApp` uses for the two-pass glow pipeline: a reduced-gain pass feeds the `GlowCompositor` FBO, and a full-gain pass renders the primary layer.

## Integration

- **`ofApp`** owns one instance of each mode as a direct member. It calls `setup()` on startup, `setMaps(&imageMaps)` after `reloadAssets()`, `setParams(...)` + `update(dt)` in `ofApp::update()`, and `drawWithGain(fittedRect, gb)` in `ofApp::drawScene()`. The active mode is selected by `ofApp::setExperienceMode(ExperienceMode)`, which calls `resetActiveExperienceMode()` on the newly selected instance.
- **`ControlPanel` / `ControlRouter`** — GUI parameter values (Tron speed, Fire spawn rate, Ant pheromone decay, etc.) are read from `ControlState` each frame in `ofApp::update()` and forwarded to the matching mode via `setParams()`. No mode reads GUI state directly.
- **`ImageMapProcessor`** — Provides the grout mask, grout attraction float image, and spawn channels. Passed to each mode via `setMaps()`; modes hold only a raw const pointer and treat it as read-only.
- **`GlowCompositor`** — `ofApp` captures the reduced-gain `drawWithGain` call into a glow FBO; the compositor then blurs and composites it over the main layer.
- **`Core/AppTypes.h`** — Defines the `ExperienceMode` enum (Water, Tron, PacmanAuto, PacmanPlayer, Fire, Ant, Ink) used by both `ofApp` and the `ExperienceModeSystem` interface.
