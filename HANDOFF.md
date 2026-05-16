# Engineering Handoff — openframework-exp (Fireplace Particle Simulator)

**Branch:** `feat/fireplace-app/spawn-pt-editor`  
**Date:** 2026-05-15  
**Sim grid:** 640 × 360 px (fixed; window/display can differ)

---

## 1. Particle Class

**File:** [src/Simulation/Particle.h](src/Simulation/Particle.h)

```cpp
class Particle {
    bool      active;           // slot occupancy in fixed pool
    glm::vec2 position;         // sim-space pixels (0,0 = top-left)
    glm::vec2 velocity;         // sim px / second
    float     life;             // elapsed seconds since spawn
    float     maxLife;          // randomly assigned at spawn (minParticleLife..maxParticleLife)
    float     energy;           // 1.0 = fully opaque; fades linearly over last 30% of maxLife
    uint8_t   collisionStreak;  // consecutive frames where a collision was resolved (anti-stuck)
};
```

**No per-particle color or age-phase enum.** Color, alpha, and tint live entirely in `ParticleDrawStyle` (passed at draw time). Particles don't store collision-impact velocity; it is available inside `applyStoneCollisionVelocity` at the moment of resolution but not persisted.

---

## 2. Simulation Architecture

### Mode system

Modes are **separate concrete classes**, all inheriting the thin virtual interface:

```
ExperienceModeSystem (abstract)  [src/Modes/ExperienceModeSystem.h]
    ├── TronMode       [src/Modes/TronMode.h]
    ├── PacmanMode     [src/Modes/PacmanMode.h]  — instantiated twice (Auto / Player)
    ├── FireMode       [src/Modes/FireMode.h]
    ├── AntMode        [src/Modes/AntMode.h]
    └── InkMode        [src/Modes/InkMode.h]
```

**Water mode is the exception** — it is not a subclass. Its simulation (`ParticleSystem`, `WetnessBuffer`, `WaterField`) runs inline in `ofApp`. All other modes receive `update(dt)` and `draw(fittedRect)` calls.

Active mode is tracked as `ExperienceMode` enum in `ofApp`. Switching calls `setExperienceMode()` which resets the outgoing mode and activates the incoming one.

### Particle update / render ownership

| Concern | Class | File |
|---|---|---|
| Particle physics + spawn | `ParticleSystem::update()` | [src/Simulation/ParticleSystem.cpp](src/Simulation/ParticleSystem.cpp) |
| Wetness accumulation | `WetnessBuffer` | [src/Simulation/WetnessBuffer.h](src/Simulation/WetnessBuffer.h) |
| Water body / flow | `WaterField` | [src/Simulation/WaterField.h](src/Simulation/WaterField.h) |
| Scene composition | `WaterRenderer::drawScene()` | [src/Render/WaterRenderer.h](src/Render/WaterRenderer.h) |
| Glow pass | `GlowCompositor` | [src/Render/GlowCompositor.h](src/Render/GlowCompositor.h) |

---

## 3. Rendering Path

### Particle draw

**CPU-side batched mesh, no shaders on the particle geometry itself.**

`ParticleSystem::draw()` ([ParticleSystem.cpp:557](src/Simulation/ParticleSystem.cpp#L557)) builds two `ofMesh` objects per frame:

- **`lines`** (`OF_PRIMITIVE_LINES`) — velocity tail: head − vel × 0.04 s, one segment per particle
- **`circles`** (`OF_PRIMITIVE_TRIANGLES`) — 10-segment fan at the head position

Both are flushed in two draw calls (one each). No VBO management; `ofMesh` handles the upload internally.

Color per vertex: `ofColor(tintR, tintG, tintB, energy × highlightAlpha)` — all uint8.

Blend mode: **additive** by default (`ParticleDrawStyle::additiveBlend = true`); can be toggled to standard alpha blend per-style.

### Glow compositor

[src/Render/GlowCompositor.h](src/Render/GlowCompositor.h) — two FBOs + a **separable Gaussian blur GLSL shader**.

1. `beginEmissiveCapture()` — redirect drawing into a half-res or third-res FBO
2. Draw emissive content (particles, water highlights) into that FBO
3. `endEmissiveCaptureAndBlur()` — ping-pong blur passes (horizontal then vertical)
4. `drawAdditiveComposite(intensity, brightnessMul)` — additively blends the blurred FBO into the main framebuffer

Hi-res mode = half-res FBO; lo-res mode = third-res. Toggled by `pPolishGlowHiRes`.

### Final scene FBO

`ofApp` renders everything into `finalSceneFbo`, then `ProjectionMapper` warps it to the projector output.

### Layer draw order (Water mode)

1. Mask image (stone texture)
2. `WaterField::drawMapped()` — colored water body texture
3. `WetnessBuffer::drawMapped()` — soft cyan wetness overlay
4. `ParticleSystem::draw()` — particle mesh
5. Calibration overlay (if visible)
6. Glow composite (additive, on top)

---

## 4. Parameter / Config System

### Live parameters

All tunables are **`ofParameter<T>`** members of `ControlPanel` ([src/Controls/ControlPanel.h](src/Controls/ControlPanel.h)).

- Displayed via **`ofxGui`** (accordion panels, one per subsystem)
- Wired to runtime structs (`ParticleTunables`, `WetnessSimParams`, etc.) each frame in `ofApp::update()`
- Also reachable over **WebSocket / HTTP** via `WebControlServer` + `WebParamBindings` — changes are applied to `ControlRouter` on the main thread and broadcast back to all connected browsers

No OSC, no YAML, no XML — **JSON only** (presets + WebSocket protocol).

### Preset system

**File:** [src/Controls/PresetManager.h](src/Controls/PresetManager.h)

- JSON files in `bin/data/presets/`
- Metadata: `{ id, label, description, mode, tags[], piSafe }`
- Loaded via `PresetManager::loadPreset(id)` → `applyJsonToControlPanel()` → ofParameter values updated → runtime structs pick up values next frame
- Next/prev UI buttons on the `ofxGui` panel; also triggerable over WebSocket
- **Not per-experience-mode** — any preset can be loaded regardless of active mode

### Spawn config persistence

**File:** [src/SpawnConfig/SpawnConfigManager.h](src/SpawnConfig/SpawnConfigManager.h)

- Stored as a JSON array in `data/spawn-configs/<maskId>.json`
- Thread-safe (mutex-guarded read/write from HTTP handler thread → main thread callback)
- Not part of the main preset system; keyed to the active mask image

---

## 5. Spawn System

### Data types ([src/Core/AppTypes.h](src/Core/AppTypes.h))

| Type | What it is |
|---|---|
| `SpawnChannel { xStart, xEnd }` | Horizontal grout opening in sim-space pixels |
| `SpawnRegion { id, x, y, width, height, enabled }` | Rectangular search window in sim space |
| `SpawnConfig { id, name, useDefaultTopSpawn, regions[] }` | Named config grouping regions |
| `CachedSpawnRegion { region, channels[] }` | Region + discovered channels (runtime cache) |

### How spawning works

`ParticleSystem::spawnOne()` ([ParticleSystem.cpp:273](src/Simulation/ParticleSystem.cpp#L273)):

1. **Default top-band:** if no custom config, picks a random `SpawnChannel` from the top few rows of the grout mask (scanned by `ImageMapProcessor::rebuildSpawnChannels()`)
2. **Custom regions:** when `setSpawnRegions()` is called with a `CachedSpawnRegion*`, slots are randomly selected across all regions + optionally the top band. Each slot then picks a random channel within that region.
3. Newly spawned particle gets random `maxLife ∈ [minParticleLife, maxParticleLife]`, small random initial horizontal velocity, and a downward vertical bias.

Multiple emitters are naturally supported — each `CachedSpawnRegion` acts as an independent emitter pool.

### Spawn config activation flow

HTTP POST → `WebControlServer::onSpawnConfigsApi()` → queues `(maskId, configId)` → main thread `onSpawnConfigActivate()` → `ImageMapProcessor::rebuildSpawnRegions()` → `ParticleSystem::setSpawnRegions()`.

---

## 6. Collision System

### Maps

`ParticleCollisionMaps` ([ParticleSystem.h:30](src/Simulation/ParticleSystem.h#L30)):

| Field | Type | What it is |
|---|---|---|
| `collision` | `const ofPixels*` | Grayscale; pixel ≥ 128 = solid stone |
| `boundaryNormals` | `const ofFloatPixels*` | RG = normalized outward boundary direction (into grout) |
| `mapWidth/Height` | `int` | Must match pixel dimensions of both maps |

Both maps live in `ImageMapProcessor` and are rebuilt on mask load via `processDerivedMaps()`.

### Resolution

`ParticleSystem::update()` checks two pixels per particle per frame: `prevPos` and `nextPos`.

| Case | Action |
|---|---|
| Neither solid | Move freely |
| `nextPos` solid | Stay at `prevPos`; reflect velocity via `applyStoneCollisionVelocity()` |
| `prevPos` solid (already embedded) | Push out along boundary normal; reflect velocity |
| `collisionStreak ≥ 16` | Deposit wetness trail; `particle.reset()` (kill stuck particle) |

### What the particle knows at collision time

- `velocity` before and after reflection — both available in `applyStoneCollisionVelocity`
- `collisionStreak` — consecutive blocked frames (uint8, caps at 255)
- Boundary normal `N` — sampled from `boundaryNormals` or computed on-the-fly from the grayscale gradient

**Impact velocity is not stored on the particle.** If you need it (e.g., for sparks/events), you must capture `glm::length(velocity)` before calling `applyStoneCollisionVelocity`.

### Grout capture

`ParticleGroutMaps` provides a float attraction field. When a particle is over high-attraction grout, a `captureBlend` (0–1) is computed that modifies bounce, friction, and drift. Particles in grout channels are gently steered along the attraction gradient.

---

## 7. Performance Constraints

| Constraint | Value |
|---|---|
| Particle pool (hard cap) | 4 096 (`AppConfig::MAX_PARTICLES`) |
| Sim grid | 640 × 360 |
| FireMode ember pool | 2 048 (separate fixed array) |
| Wetness buffer | Downsampled (configurable; typically ÷4 = 160×90) |
| Water field | Same downsample as wetness |
| Draw calls per particle frame | 2 (`ofMesh` lines + circles) |
| Glow blur | 2 FBO ping-pong passes (separable shader) |
| Target frame rate | 60 Hz |

Bottleneck is **CPU** (particle loop, wetness deposit, water flow). No GPU compute. Reducing `spawnRate` or `MAX_PARTICLES` is the main lever for Pi / embedded targets; `piSafe` preset metadata flags configs suitable for lower-powered hardware.

---

## 8. Color Format Summary

| Layer | Format | Alpha? |
|---|---|---|
| Particle vertices | `ofColor` (uint8 RGBA) | Yes — driven by `energy × highlightAlpha` |
| ParticleDrawStyle tint | `float tintR/G/B` (linear 0–1) | No — converted to uint8 at draw time |
| WaterField colors | `glm::vec3` (linear 0–1) | No — alpha computed from amount field |
| WetnessBuffer overlay | `ofTexture` grayscale | Yes — amount mapped to alpha |
| Glow compositor | RGBA FBO | Yes — additive composite, alpha discarded on blend |

Alpha is important for trails: wetness and water use per-cell amount values mapped to alpha; particles use `energy` fading; glow uses additive blending (alpha channel irrelevant for final composite).

---

## 9. Key File Map

| Area | File |
|---|---|
| Particle struct | [src/Simulation/Particle.h](src/Simulation/Particle.h) |
| Particle sim + spawn + draw | [src/Simulation/ParticleSystem.h](src/Simulation/ParticleSystem.h) / [.cpp](src/Simulation/ParticleSystem.cpp) |
| All tunables | [src/Simulation/ParticleSystem.h — ParticleTunables](src/Simulation/ParticleSystem.h#L46) |
| Mode enum + spawn types | [src/Core/AppTypes.h](src/Core/AppTypes.h) |
| Mode interface | [src/Modes/ExperienceModeSystem.h](src/Modes/ExperienceModeSystem.h) |
| ofxGui parameters | [src/Controls/ControlPanel.h](src/Controls/ControlPanel.h) |
| Preset loading | [src/Controls/PresetManager.h](src/Controls/PresetManager.h) |
| Mask → collision/grout/normals | [src/ImageMaps/ImageMapProcessor.h](src/ImageMaps/ImageMapProcessor.h) |
| Spawn config CRUD | [src/SpawnConfig/SpawnConfigManager.h](src/SpawnConfig/SpawnConfigManager.h) |
| HTTP + WebSocket server | [src/WebControl/WebControlServer.h](src/WebControl/WebControlServer.h) |
| Glow FBO + blur | [src/Render/GlowCompositor.h](src/Render/GlowCompositor.h) |
| Scene composition | [src/Render/WaterRenderer.h](src/Render/WaterRenderer.h) |
| App root + mode switching | [src/ofApp.h](src/ofApp.h) |
| Sim/screen coordinate mapping | [src/Core/SimScreenCoords.h](src/Core/SimScreenCoords.h) |
