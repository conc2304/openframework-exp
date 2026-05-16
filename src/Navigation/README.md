# Navigation

## Overview

The Navigation module provides mask-driven steering for autonomous agents moving through grout channels in the simulation. It samples a grout-mask image and a float attraction map (both supplied by `ImageMapProcessor`) to score candidate headings without any per-frame heap allocations, keeping steering logic fully decoupled from any specific game mode.

## Files

- `MaskNavigator.h` — `MaskNavigator` class and its two public data structures (`MaskNavigatorParams`, `MaskNavigatorSteerResult`); declares the `steer()`, `isGroutSim()`, and `isTraversable()` interface.
- `MaskNavigator.cpp` — Implements arc-sampling steering: rotates the current heading across a configurable angular sweep, scores each candidate via grout lookahead, forward bias, centering gradient, and optional pellet attraction, then returns the best direction.
- `ChannelAgent.h` — Plain data struct (`ChannelAgent`) representing a single agent navigating grout channels: 2-D simulation position, current direction, pellet count, and mouth-open animation state.

## Key Concepts

- **Arc sampling** — `steer()` rotates the agent's forward vector across `[-steeringAngleDeg, +steeringAngleDeg]` in `steeringStepDeg` increments, casting `lookAheadSamples` probes up to `lookAheadDistance` pixels along each candidate direction.
- **Scoring function** — Each candidate direction accumulates `groutHits - 2*stoneHits` (traversability), a `forwardBias * dot(cand, fwd)` momentum term, a `centeringStrength * dot(cand, gradDir)` centering term pulled from a finite-difference gradient of the float attraction map, and an optional `pelletAttraction * dot(cand, pelletDir)` target-seeking term.
- **Grout / attraction map lookup** — Both `isGroutSim()` and `groutAttractionSim()` convert simulation-space pixel coordinates to UV, clamp to map bounds, and sample directly from `ofPixels` / `ofFloatPixels` — zero allocations per call.
- **`MaskNavigatorParams`** — All tunable scalars are grouped into a plain struct so callers can construct override copies (e.g. a wider-arc "recovery" pass) without mutating shared state.

## Integration

**Who calls Navigation:**

- `Modes/PacmanMode` — holds a `MaskNavigator navigator_` and a `ChannelAgent agent_`; calls `navigator_.steer()` each tick for the Pacman agent and for each ghost, with override `MaskNavigatorParams` copies for recovery passes.
- `Modes/AntMode` — holds a `MaskNavigator navigator_` and per-ant `ChannelAgent` structs; calls `navigator_.steer()` to direct slime-mold style agents through grout while overlaying pheromone field steering.

**What Navigation calls:**

- `ImageMaps/ImageMapProcessor` — accessed via a raw pointer set by `setMaps()`; reads `getGroutMask()` (`ofImage`) for binary traversability and `getGroutAttraction()` (`ofFloatImage`) for the centering gradient.
- `Core/AppConfig` — reads `AppConfig::SIM_WIDTH` / `SIM_HEIGHT` to convert simulation-space coordinates to map UV space.
