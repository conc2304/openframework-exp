# Color + Wetness System — Implementation Deep-Dive Handoff

Answers the three integration questions: how particle color works, how wetness is accumulated/rendered, and where the composite pipeline blends them. Every claim is sourced directly from the implementation files.

---

## 1. Wetness System — Implementation Details

### Storage format

`WetnessBuffer` is a **single-channel float CPU array** — no RGB, no packed GPU format.

```cpp
// WetnessBuffer.h:60
std::vector<float> cells;   // one float per grid cell [0, wetnessMax]
```

### Grid resolution

Sim runs at **640 × 360**. Wetness is downsampled **4×**, so the buffer is **160 × 90**.

```cpp
// AppConfig.cpp:15
int AppConfig::wetnessDownsample() { return 4; }

// ofApp.cpp:165
wetness.setup(sw, sh, AppConfig::wetnessDownsample());   // setup(640, 360, 4)
```

### CPU vs GPU

Fully CPU. The float grid lives in `std::vector<float>`. The GPU sees a **160×90 GRAY 8-bit texture** rebuilt each frame:

```cpp
// WetnessBuffer.cpp:122 — syncTextureIfDirty
allocPix.allocate(cellW, cellH, OF_PIXELS_GRAY);   // 8-bit grayscale
// normalize float → uint8, upload
uploadPixels[i] = (uint8_t)(cells[i] * displayNormInv * 255);
tex.loadData(px);
```

Upload cost: **14 400 bytes per frame** (160 × 90 × 1).

### Decay — scalar, not per-channel

Per-frame exponential decay applied to every cell uniformly:

```cpp
// WetnessBuffer.cpp:56
const float decayPow = pow(wetnessDecayRate, dt * 60.f);
for(float & c : cells) c *= decayPow;
```

Diffusion is a 4-neighbor CPU blend on the same scalar grid:

```cpp
// WetnessBuffer.cpp:67
cells[idx] = (1.f - alpha) * c + alpha * neighborAverage;
```

There is no per-channel decay because there are no color channels.

### Deposit path

`depositSegmentSim` fires 2–8 bilinear samples along the previous→current particle segment. Amount scales with energy × speed × pool blend (slow/stuck/grout particles deposit more). Called from `ParticleSystem::update` inside `depositWetnessTrail` lambda every frame per active particle.

### Render color — **hardcoded at draw time, not stored**

The wetness texture carries only brightness. Cyan appearance comes from a hardcoded `ofSetColor` in `drawMapped`:

```cpp
// WetnessBuffer.cpp:212
ofEnableBlendMode(OF_BLENDMODE_ADD);
ofSetColor(70, 190, 255, 95);   // R=70 G=190 B=255 A=95 — compile-time constant
tex.draw(imageRectOnScreen);
```

**Implication:** there is no color stored in wetness. Color bleed from particles into trails does not exist yet. The tint/alpha are not exposed to `ControlState` or the web UI.

---

## 2. Particle Color System — Architecture

### Master gate: `enabled` defaults to false

`ParticleColorTunables::enabled = false` by default. When false:
- `evaluate()` returns white `(1,1,1,1)`.
- `draw()` falls back to flat `tintR/G/B` from `ParticleDrawStyle`.
- Zero extra CPU cost.

### Particle struct — color fields

```cpp
// Particle.h:25
float colorSeed = 0.f;              // random [0..1) at spawn; stable for lifetime
std::uint16_t spawnRegionId = 0;    // which spawn region (0 = top-band)
ofFloatColor spawnColor {1,1,1,1};  // precomputed at spawn from spawnGradient
float collisionEnergy = 0.f;        // [0..1], accumulates on impact, decays to 0
```

`spawnColor` is precomputed and stored on the particle, but `draw()` does not read it directly — it calls `evaluate()` which re-samples all active contributors.

### Spawn color assignment

```cpp
// ParticleSystem.cpp:354
p.colorSeed = rngU01(rngState);   // random [0..1) — stable for particle lifetime
if(colorTunables && colorTunables->enabled && !colorTunables->spawnGradient.empty()) {
    p.spawnColor = colorTunables->spawnGradient.sample(p.colorSeed);
} else {
    p.spawnColor = {1.f, 1.f, 1.f, 1.f};
}
```

### Color evaluation — per-draw, weighted linear blend

`ParticleColorSystem::evaluate()` runs **once per active particle per draw call** (not cached between frames). It blends up to 5 contributors in linear RGB:

| Contributor | Gradient input `t` | Controlled by |
|-------------|-------------------|---------------|
| Spawn | `p.colorSeed` [0..1) | `spawnGradient` |
| Lifetime | `p.life / p.maxLife` | `lifetimeGradient` |
| Velocity | speed normalized to `[speedMin, speedMax]` | `velocityGradient` |
| Direction | `vy/speed * 0.5 + 0.5` (0=up, 1=down) | `directionGradient` |
| Collision flash | `p.collisionEnergy` [0..1] | `collisionGradient` |

Post-blend modifiers (in HSB space):
- **Noise**: `ofNoise(x * scale, y * scale, time * speed)` → shifts H/S/B independently.
- **Hue rotation**: global `hueOffset_` accumulates `dt` per frame, multiplied by `hueRotateSpeed × hueRotateAmount`.

### ColorGradient data type

```cpp
// ParticleColorSystem.h:10
struct ColorStop { float t; ofFloatColor color; };
struct ColorGradient { std::vector<ColorStop> stops; ofFloatColor sample(float t) const; };
```

Linear RGB interpolation. Stored as `ofJson` arrays on `ControlPanel` fields (not in `ControlRouter`, which handles scalars only).

### Draw path — two ofMesh calls regardless of particle count

```cpp
// ParticleSystem.cpp:609
const bool useColorSystem = style.colorSystem && style.colorTunables
                            && style.colorTunables->enabled;
// per particle:
if(useColorSystem) {
    const ofFloatColor fc = style.colorSystem->evaluate(p, *style.colorTunables);
    col = ofColor(fc.r * bm * 255, fc.g * bm * 255, fc.b * bm * 255, a);
} else {
    col = ofColor(rC, gC, bC, a);   // flat tint from ParticleDrawStyle
}
// batched into ofMesh lines + ofMesh circles — 2 draw calls total
```

### Flat tint when color system is OFF

In `ofApp::draw` ([ofApp.cpp:699](src/ofApp.cpp#L699)), the flat tint is derived from `renderWaterCyanMix`:

```cpp
const float cyanMix = glm::clamp(rc.renderWaterCyanMix, 0.f, 1.f);
waterBright = mix(vec3(0.1f, 0.52f, 0.82f), vec3(0.2f, 0.86f, 0.98f), cyanMix);
particleDraw.tintR = waterBright.r;
particleDraw.tintG = waterBright.g;
particleDraw.tintB = waterBright.b;
// color system pointers are also set here, bypassing tint when enabled:
particleDraw.colorSystem = &colorSystem_;
particleDraw.colorTunables = &colorTunables_;
```

---

## 3. Render / Composite Pipeline

### Draw order — `WaterRenderer::drawScene`

```
Step  Layer                   Blend mode         Notes
────  ──────────────────────  ─────────────────  ────────────────────────────────────
 1    Background fill         normal             ofSetColor(18, 16, 22)
 2    Mask image              normal/alpha       maps.drawFit()
 3    Wetness overlay         ADDITIVE           ofSetColor(70, 190, 255, 95) ← hardcoded
 4a   [Glow capture]          ADDITIVE           water + particles at reduced gain
 4b   [Gaussian blur 2-pass]  —                  half/third-res FBO
 5    WaterField              (own blend)        water->drawMapped()
 6    Particles               ADDITIVE           particles.draw() with full style
 7    Glow composite          ADDITIVE           blurred emissive FBO × glowIntensity
```

**Wetness (step 3) is drawn before particles (step 6) and never enters the glow pipeline.**

### GlowCompositor — inline shader, no external files

Two `ofFbo` at half-res (or third-res). Format `GL_RGBA`. Blur is a 9-tap separable Gaussian written as an inline GLSL string (GL 1.20, 1.50+, ES 2.0, ES 3.0 variants). No `.frag` or `.vert` files on disk. Composite is additive.

---

## 4. Existing Color Parameters in ControlState / WebUI

The particle color system is fully wired ([ControlState.h:65](src/Controls/ControlState.h#L65)):

```
waterColorEnabled                   bool    (master gate, default false)
waterColorSpawnEnabled / Weight / Variation
waterColorLifetimeEnabled / Weight
waterColorVelocityEnabled / Weight / SpeedMin / SpeedMax
waterColorDirectionEnabled / Weight
waterColorHueSpeed / HueAmount
waterColorNoiseEnabled / Weight / Scale / Speed / Hue / Sat / Bri
waterColorCollisionEnabled / Weight / Intensity / Decay
```

Gradients are on `ControlPanel`: `pColorSpawnGradient`, `pColorLifetimeGradient`, `pColorVelocityGradient`, `pColorDirectionGradient`, `pColorCollisionGradient` — all `ofJson` arrays.

**Wetness color has no parameters.** The `ofSetColor(70, 190, 255, 95)` in `WetnessBuffer::drawMapped` has no `ControlState` entry and is not in `WebParamBindings`.

---

## 5. Performance Constraints

| Dimension | Value |
|-----------|-------|
| Sim resolution | 640 × 360 |
| Max particles | **4 096** (`AppConfig::MAX_PARTICLES`) |
| Wetness grid | **160 × 90** (4× downsample) |
| Wetness CPU storage | 57.6 KB float (160×90×4) |
| Wetness GPU upload | 14.4 KB/frame (160×90 GRAY u8) |
| Glow FBOs | ½ or ⅓ window res, GL_RGBA |
| Wetness compute | CPU only |
| Particle color eval | CPU, once per active particle per draw |

**RK3399 notes (Mali-T860 MP4):** fill-rate limited. Additive blending of multiple full-screen layers is the GPU risk. 4096 per-particle color evaluations per draw are acceptable if noise is disabled; `ofNoise` adds 4–6 multiplies per call, ~24 576 extra FLOPs/frame if noise is on.

RGB wetness upgrade cost: 160×90×3 floats = 43.2 KB CPU (trivial), ~57 KB RGBA u8 upload per frame (fine for RK3399 bus).

---

## 6. Gap Analysis

| Capability | Status |
|-----------|--------|
| Particle RGB color (screen) | ✅ Done — `ParticleColorSystem`, gated by `enabled` |
| Wetness brightness accumulation | ✅ Done — scalar float CPU grid |
| Wetness render color as parameter | ❌ Hardcoded in `WetnessBuffer.cpp:212` |
| Particle color bleed into wetness trails | ❌ Deposit is scalar; no color passed |
| Wetness per-cell RGB storage | ❌ Single `float` per cell |
| Wetness tint in ControlState / WebUI | ❌ No entry exists |

---

## 7. Modification Paths

### Path A — Expose wetness render tint as parameters (cheapest, ~1h)

Parameterize `ofSetColor(70, 190, 255, 95)` without touching storage or deposit.

Files to change:
1. `WetnessBuffer.h/.cpp` — add `ofFloatColor tintColor` argument to `drawMapped()`
2. `ControlState.h` — add `waterWetnessTintR/G/B/A` (4 floats)
3. `ControlKeys.h` — 4 new keys
4. `ControlPanel.h/.cpp` — 4 `ofParameter<float>`
5. `WebParamBindings.cpp` — 4 bindings in the existing `Water / Wetness` group
6. `ofApp.cpp` — pass tint from `ControlState` into `wetness.drawMapped()`

`WaterRenderer` needs no change (it delegates to `drawMapped`).

### Path B — Particle color bleed into wetness trails (most impactful, ~1 day)

Store per-cell RGB alongside brightness so trails carry particle color.

Structural changes:
1. `WetnessBuffer.h/.cpp`:
   - Add `std::vector<glm::vec3> colorCells` parallel to `cells`
   - Add `ofFloatColor particleColor` arg to `depositAtSim` / `depositSegmentSim`
   - Decay/diffusion loops run 3× (one per channel) — or vectorize with `glm::vec3`
   - `syncTextureIfDirty`: allocate `GL_RGB` or `GL_RGBA` texture, pack R/G/B from `colorCells` and A from `cells`
   - `drawMapped`: draw RGBA texture with `ofSetColor(255)` instead of tint

2. `ParticleSystem.cpp` — `depositWetnessTrail` lambda must evaluate particle color and pass it. To avoid double-evaluation per frame, cache the color on the particle between update and draw (a `glm::vec3 cachedColor` field on `Particle`), or accept a small redundant evaluation.

3. `ParticleSystem.h` — `depositSegmentSim` signature gets a `glm::vec3 color` parameter.

4. `ofApp.cpp` — the `update` call passes `&colorSystem_` + `&colorTunables_` so the trail deposit can sample color.

**Performance caveat for RK3399:** cache color per particle per frame (not re-evaluate per deposit sample). Otherwise up to 8 samples × 4096 = 32 k evaluations/frame on the update thread.

### Path C — Gradient colorize wetness at render time (middle ground, ~2h)

Keep wetness scalar, but map its normalized value through a user-defined gradient at draw time (CPU or cheap GPU). Zero change to storage or deposit. A new gradient parameter in `Water / Wetness` group. Implementation options: CPU colorize into RGBA uploadPixels, or a minimal fragment shader uniform.
