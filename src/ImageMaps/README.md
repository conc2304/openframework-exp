# ImageMaps

## Overview

`ImageMaps` is a single-class module responsible for loading a greyscale mask image (the "fireplace mask") and deriving all spatial data structures the simulation needs from it. On load it classifies every pixel as stone or grout, then computes collision geometry, grout-attraction fields, boundary normals, and valid particle-spawn channels. All downstream modules consume these read-only maps by pointer; nothing outside this module writes to the pixel data.

## Files

- **`ImageMapProcessor.h`** — Class declaration: public API for loading, reprocessing, querying derived maps, and drawing debug overlays.
- **`ImageMapProcessor.cpp`** — Full implementation: image I/O, per-pixel classification, morphological dilation, separable box-blur, gradient-based normal computation, spawn-channel scanning, and debug rendering.

## Key Concepts

**Mask classification** — The raw mask is thresholded at luminance 128. Pixels above the threshold are *stone*; the complement is *grout*. An `invertMask` flag swaps the two classifications and triggers a full reprocess.

**Derived maps** (all computed by `processDerivedMaps`):
| Map | Type | Description |
|---|---|---|
| `stoneMask` | `ofImage` (grayscale) | Binary stone pixels. |
| `groutMask` | `ofImage` (grayscale) | Complement of stone. |
| `collisionMask` | `ofImage` (grayscale) | Stone expanded by a 2-px Chebyshev dilation — gives particles a margin to bounce off. |
| `groutAttraction` | `ofFloatImage` (grayscale) | Blurred grout field (3 passes, radius 2); used to pull captured particles toward grout channels. |
| `boundaryNormals` | `ofFloatImage` (RG) | Finite-difference gradient of the stone mask, normalised. RG encodes the inward-pointing direction at stone/grout boundaries. A debug preview (`boundaryNormalsDbg`) remaps the same data to an 8-bit RGB image for display. |

**Spawn channels** — `rebuildSpawnChannels(bandHeightSim, minChannelWidthSim)` scans the top `bandHeightSim` rows of the *simulation grid* (640×360), maps each column into the mask image via bilinear UV, and identifies horizontal runs of grout-valid columns with width ≥ `minChannelWidthSim`. Each run becomes a `SpawnChannel {xStart, xEnd}` in simulation-space coordinates.

**Spawn regions** — `rebuildSpawnRegions(regions, minChannelWidthSim)` does the same scan but constrained to arbitrary JSON-defined rectangular `SpawnRegion` windows. Results are cached as `CachedSpawnRegion` pairs (region + its channels) and handed to `ParticleSystem::setSpawnRegions`.

**Coordinate mapping** — Sim space is a fixed 640×360 grid. All mask lookups scale sim coordinates into mask-image UV via simple ratio, then clamp.

## Integration

**`ofApp`** owns the single `ImageMapProcessor imageMaps` instance and drives its lifecycle:

- `reloadAssets()` — calls `reload()` → `processDerivedMaps()` → `rebuildSpawnChannels()` on every disk reload (key `Shift+R` or mask upload via HTTP).
- `update()` — re-calls `rebuildSpawnChannels()` only when spawn-band parameters change; extracts `collisionMask`, `boundaryNormals`, `groutAttraction`, and `groutMask` pixel pointers into `ParticleCollisionMaps` / `ParticleGroutMaps` structs passed to `ParticleSystem::update()` each frame; passes `collisionMask` to `WaterField::updatePassableFromCollision`.
- `onSpawnConfigActivate()` — calls `rebuildSpawnRegions()` then forwards the result to `ParticleSystem::setSpawnRegions`.
- `drawScene()` — calls `fittedImageRect()` and `drawFit()` for the visible mask overlay; calls `getSpawnChannels()` to draw spawn-source debug lines.

**Consumers (read-only pointer access):**

| Module | What it reads |
|---|---|
| `ParticleSystem` | `collisionMask` pixels, `boundaryNormals` pixels, `groutAttraction` pixels, `groutMask` pixels, `SpawnChannel` list, `CachedSpawnRegion` list |
| `WaterField` | `collisionMask` pixels (passable-cell table) |
| `WaterRenderer` | Passed by const-ref to `drawScene()`; reads `stoneMask`, `groutMask`, and the debug maps for overlay rendering |
| `Navigation/MaskNavigator` | Holds a `const ImageMapProcessor *`; used by Tron, Pacman, Ant modes for collision-aware pathfinding via `getStoneMask()` / `getCollisionMask()` |
| `Modes/*` (Tron, Pacman, Fire, Ant, Ink) | Each holds a `const ImageMapProcessor *` set by `setMaps()`; reads whichever derived maps their simulation logic requires |

**Events / triggers that cause reprocessing:**

- HTTP `POST /mask` — `WebControlServer` calls the `onMaskReload` lambda → `imageMaps.setActiveMask(absPath)` + `reloadAssets()`.
- HTTP spawn-config activation — `WebControlServer` calls the `onSpawnConfigActivate` lambda → `rebuildSpawnRegions()`.
- GUI `layersMaskInvert` toggle — `controlRouter` change detected in `update()` → `imageMaps.setInvertMask()` (internally re-runs `processDerivedMaps()`).
- GUI spawn-band parameters (`waterSpawnBandHeight`, `waterMinSpawnChannelWidth`) — change detected in `update()` → `rebuildSpawnChannels()`.
