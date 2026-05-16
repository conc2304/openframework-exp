# Render

## Overview

The Render module is responsible for compositing and drawing the full visual scene each frame. It combines background image maps, wetness overlays, the water field, particle systems, and a calibration overlay into a single output, with optional glow post-processing. The glow effect is implemented as a GPU-side separable Gaussian blur rendered at reduced resolution, designed to run efficiently on constrained hardware including Raspberry Pi (OpenGL ES).

## Files

- `WaterRenderer.h / WaterRenderer.cpp` — Stateless scene compositor; draws all visual layers in order (background mask, wetness, water field, particles, calibration overlay) and orchestrates optional glow capture and additive composite.
- `GlowCompositor.h / GlowCompositor.cpp` — Manages two ping-pong FBOs and an inline GLSL separable Gaussian blur shader; handles emissive capture, two-pass blur, and additive blend-back onto the main framebuffer.

## Key Concepts

**SceneDrawOptions** — Optional struct passed to `WaterRenderer::drawScene` that carries a pointer to `GlowCompositor` plus per-layer glow gain values (`glowWaterGain`, `glowParticleGain`) and a global brightness multiplier. When this is `nullptr` or `glowIntensity` is zero, glow is skipped entirely.

**SceneLayerToggles** — Struct of boolean flags and opacity values that independently enable or disable each visual layer (mask, particles, wetness, water field, calibration). Intended for development visibility control.

**Separable Gaussian blur (GlowCompositor)** — A 9-tap (radius-4) Gaussian kernel is applied in two sequential passes (horizontal then vertical) using normalized UV-space direction vectors. Internal FBOs are allocated at half resolution (high quality mode) or one-third resolution (low quality mode) to reduce GPU bandwidth. Shader source is compiled at runtime and the best-matching GLSL version for the active GL context is selected automatically (GLSL 120, 150+, GLES2, GLES3).

**Render pipeline order per frame:**
1. Fill viewport with a dark background color.
2. Draw debug map view or fitted background mask (from `ImageMapProcessor`).
3. Draw wetness overlay (`WetnessBuffer`).
4. If glow is enabled: begin emissive FBO capture, draw water field and particles at reduced gain into the FBO, end capture and run two-pass blur.
5. Draw water field (`WaterField`) at full gain.
6. Draw particles (`ParticleSystem`).
7. Draw calibration corner overlay when in calibration mode.
8. If glow blur was produced: composite it back onto the main framebuffer with additive blending.

## Integration

**Callers:**
- `ofApp` owns both `WaterRenderer renderer` and `GlowCompositor glowCompositor` as member fields. `ofApp::drawScene()` calls `renderer.drawScene(...)` passing the `GlowCompositor` via `SceneDrawOptions`, and `ofApp::windowResized()` forwards resize events to `glowCompositor.onWindowResize()`.

**Dependencies:**
- `Simulation/ParticleSystem` — provides `draw(imgRect, ParticleDrawStyle)`.
- `Simulation/WaterField` — provides `drawMapped(imgRect, debugMode)`.
- `Simulation/WetnessBuffer` — provides `drawMapped(imgRect, debugMode)`.
- `ImageMaps/ImageMapProcessor` — provides `fittedImageRect`, `drawFit`, and `drawDebugMap`.
- `Calibration/CalibrationMapper` — provides `getCornersPixel` for the calibration quad overlay.
- `Core/AppTypes` — supplies `ImageFitMode`, `AppMode`, and `MapDebugView` enums.
- `ofMain` (openFrameworks) — FBOs, shaders, blend modes, draw primitives.
