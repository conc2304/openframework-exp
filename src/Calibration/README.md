# Calibration

## Overview

The Calibration module manages a static four-corner quad that defines the projector alignment boundary within the simulation viewport. Corner positions are stored as normalized `[0, 1]` coordinates and persisted to a JSON file (`calibration.json`) via `AppConfig::calibrationFilePath()`. At runtime it provides pixel-space corners for overlay rendering, giving operators a visual reference quad over the projected surface.

## Files

- `CalibrationMapper.h` — Class declaration for `CalibrationMapper`; exposes `reload()`, `save()`, `getCornersNorm()`, and `getCornersPixel()`.
- `CalibrationMapper.cpp` — Implements JSON load/save via `ofBufferFromFile`/`ofSavePrettyJson` and the normalized-to-pixel coordinate transform.

## Key Concepts

- **Normalized quad** — Four corners (`std::array<glm::vec2, 4>`) stored in `[0, 1]` space (TL, TR, BR, BL order). Identity resets to the full unit square.
- **Pixel projection** — `getCornersPixel(viewport)` scales normalized corners by an `ofRectangle` viewport, making the struct display-resolution independent.
- **JSON persistence** — `calibration.json` (path resolved by `AppConfig::calibrationFilePath()`) holds a `version` field and a `corners` array of `{x, y}` objects. Missing or malformed files fall back silently to the identity quad.

## Integration

- **`ofApp`** owns a `CalibrationMapper calibration` member. `ofApp::reloadAssets()` calls `calibration.reload()` on startup and on shift-R hotkey. The instance is passed by const-reference into the render pipeline on every draw call.
- **`Render/WaterRenderer`** receives a `const CalibrationMapper &` in its `draw()` signature and calls `drawCalibrationOverlay()`, which uses `getCornersPixel()` to render the alignment quad on top of the scene when the debug overlay is active.
- **`Core/AppConfig`** supplies the relative data-path string (`"calibration.json"`) used by both `reload()` and `save()`.
- This module is independent of `ProjectionMapper`, which manages a separate interactive four-corner warp (`projection_calibration.json`) with mouse/keyboard editing and web API exposure.
