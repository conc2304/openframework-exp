# Simulation

## Overview

This directory implements the particle-based water simulation at the core of the Water experience mode. Particles fall under gravity through a stone/grout obstacle field, depositing "wetness" and accumulated water into low-resolution CPU buffers that are then rendered as wet trails and pooling streams. The simulation is entirely CPU-side and data-driven; all tunables are passed in as plain structs each frame — there is no internal state that touches the GUI or web layer directly.

## Files

- **Particle.h / Particle.cpp** — POD struct for a single simulation droplet: position, velocity, life, energy (opacity weight), per-particle color seed, spawn region ID, pre-sampled spawn color, and collision-energy accumulator. `reset()` zeroes all fields.
- **ParticleSystem.h / ParticleSystem.cpp** — Fixed-size pool (sized by `AppConfig::MAX_PARTICLES`) that spawns, integrates, collides, and draws all active particles. Reads `ParticleTunables`, `ParticleCollisionMaps`, `ParticleGroutMaps`, and optional `WetnessBuffer` / `WaterField` pointers each frame. Owns the XOR-shift RNG and spawn-credit accumulator. Renders via two batched `ofMesh` draw calls (trail lines + circle fans).
- **ParticleColorSystem.h / ParticleColorSystem.cpp** — Stateful color evaluator. Maintains a global hue-rotation clock and noise-time offset (`update(dt)`). `evaluate(particle, tunables)` blends up to five per-particle color sources (spawn gradient, lifetime gradient, velocity gradient, direction gradient, collision flash) with configurable weights, then applies optional noise modulation in HSB space and a global hue rotation.
- **CollisionField.h / CollisionField.cpp** — Stub that stores the simulation-space grid dimensions for the stone obstacle field. Actual pixel data is held in `ImageMapProcessor` and passed to `ParticleSystem` via `ParticleCollisionMaps` each frame.
- **GroutField.h / GroutField.cpp** — Stub analogous to `CollisionField` for grout channel data. Same pattern: dimensions only; real pixel data lives in `ImageMapProcessor`.
- **WetnessBuffer.h / WetnessBuffer.cpp** — Downsampled CPU float grid that accumulates wetness deposits from particle trails. Applies exponential decay and 4-neighbor diffusion each frame (`applyDecayAndDiffuse`). Uploads a grayscale GPU texture for rendering. Deposit is bilinear; segment traversal multi-samples the trail at up to 8 positions.
- **WaterField.h / WaterField.cpp** — Downsampled float grid for flowing water bodies. Accepts deposits from particles (same segment-sampling as `WetnessBuffer`), then simulates gravitational hydraulic-head flow (Jacobi relaxation) and lateral diffusion each frame (`advance`). Uploads an RGBA GPU texture with a configurable two-color (deep / bright) palette for stream visualization.

## Key Concepts

**Particle pool with spawn credit.** `ParticleSystem` pre-allocates all slots at startup. A floating-point `spawnCredit` accumulates `spawnRate * dt` per frame; integer credits are consumed by `spawnOne`, which round-robins across inactive slots. This avoids frame spikes from burst spawning.

**Spawn regions.** Particles can be seeded from (a) the full top-band, (b) image-derived `SpawnChannel` ranges extracted from the stone mask, or (c) custom `CachedSpawnRegion` rectangles pushed via HTTP. All three sources are selected uniformly at random each spawn, with `useDefaultTopSpawn` controlling whether top-band slots compete alongside custom regions.

**Collision and grout maps.** Both are passed as non-owning pixel pointers each frame (`ParticleCollisionMaps`, `ParticleGroutMaps`). Collision is binary (grayscale ≥ 128 = solid); normal lookup prefers a precomputed `ofFloatPixels` boundary-normal map and falls back to a Sobel gradient. Grout capture uses a smoothstep ramp on the attraction value; captured particles get reduced drift, extra damping, and velocity alignment along the attraction gradient.

**Collision energy.** On each solid-boundary hit, `Particle::collisionEnergy` is boosted proportionally to impact speed. It decays each frame and drives the collision-flash color channel in `ParticleColorSystem`.

**Layered color pipeline.** `ParticleColorTunables` exposes five independently weighted color sources (spawn gradient, lifetime, velocity, direction, collision flash). `ParticleColorSystem::evaluate` blends them by weight, then applies spatial noise (in HSB) and a global time-varying hue rotation. When the color system is disabled, `ParticleSystem::draw` falls back to a plain RGB tint.

**WetnessBuffer vs WaterField.** Both are downsampled float grids with decay and diffusion, but differ in purpose and physics. `WetnessBuffer` is a simple trail accumulator with isotropic diffusion — it visualizes where water has recently passed. `WaterField` adds gravitational head-gradient flow (Jacobi relaxation, configurable iterations) and lateral diffusion to simulate pooling and streaming behavior; it also respects a passable-cell mask derived from the collision image.

## Integration

**`ofApp`** owns one instance of each class in this directory as direct members. Each frame (`ofApp::update`):

1. `ControlPanel` / `ControlRouter` scalars are copied into `ParticleTunables`, `WetnessSimParams`, and `WaterFieldParams` structs.
2. `ImageMapProcessor` supplies non-owning pixel pointers that are packed into `ParticleCollisionMaps` and `ParticleGroutMaps`.
3. `water.updatePassableFromCollision` is called to sync the solid mask.
4. `colorSystem_.update(dt)` advances hue and noise clocks.
5. `wetness.applyDecayAndDiffuse` runs before particle deposition.
6. `particles.update(...)` drives physics, collision, grout capture, and deposits into `WetnessBuffer` and `WaterField`.
7. `water.advance(dt, ...)` runs hydraulic flow.
8. Both buffers sync their GPU textures (`syncTextureIfDirty`).

**`SpawnConfigManager`** (via `WebControlServer`) calls `particles.setSpawnRegions` / `clearSpawnRegions` on the main thread when a spawn config is activated over HTTP. **`ImageMapProcessor`** supplies spawn channels that are injected via `particles.setSpawnChannels`. **`Render/WaterRenderer`** and **`GlowCompositor`** consume the textures produced by `WetnessBuffer::drawMapped` and `WaterField::drawMapped` during `ofApp::draw`. `CollisionField` and `GroutField` are initialized (`setup`) during `reloadAssets` but serve only as dimension bookkeeping; they are not queried at runtime.
