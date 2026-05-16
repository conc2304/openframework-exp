# Particle Color System — Frontend / UX Engineering Handoff

## Overview

The particle color system adds a composable, multi-influence color pipeline to Water mode. It is **off by default** (`water.color.enabled = false`), so existing UI and presets are unaffected unless a user explicitly enables it.

---

## Transport Layer

All params flow over the existing WebSocket connection and follow the same protocol as every other param in the system. No new transport primitives are needed.

### WebSocket messages (existing protocol)

| Direction | Message type | Purpose |
|---|---|---|
| Server → Client | `paramSchema` | Sent on connect; contains all param schemas + `settingsManifest` array |
| Server → Client | `state` | Full state snapshot |
| Server → Client | `paramChanged` | Single param value change |
| Client → Server | `setParam` | Set one param by `id` |
| Client → Server | `batchSetParam` | Set multiple params atomically |

### Setting a scalar param

```json
{ "type": "setParam", "id": "water.color.enabled", "value": true }
```

### Reading a scalar param

Read from the `paramSchema` initial payload or listen for `paramChanged`:

```json
{ "type": "paramChanged", "id": "water.color.spawn.weight", "value": 0.8 }
```

---

## Gradient API

Gradients are **not** scalar params — they are stored as raw JSON arrays on the backend and have a custom type in the param schema.

### Schema entry for a gradient param

```json
{
  "id": "water.color.spawn.gradient",
  "label": "Spawn Gradient",
  "type": "gradient",
  "value": [
    { "t": 0.0, "r": 0.2, "g": 0.5, "b": 0.9, "a": 1.0 },
    { "t": 1.0, "r": 0.9, "g": 0.3, "b": 0.5, "a": 1.0 }
  ],
  "group": "Water / Color",
  "modes": ["water"]
}
```

### Gradient stop format

| Field | Type | Range | Description |
|---|---|---|---|
| `t` | float | 0–1 | Position along gradient (must be sorted ascending) |
| `r` | float | 0–1 | Red (linear, **not** sRGB) |
| `g` | float | 0–1 | Green |
| `b` | float | 0–1 | Blue |
| `a` | float | 0–1 | Alpha (reserved; currently not used for particle opacity) |

### Writing a gradient

Send a `setParam` with the full array value:

```json
{
  "type": "setParam",
  "id": "water.color.spawn.gradient",
  "value": [
    { "t": 0.0, "r": 0.1, "g": 0.4, "b": 0.9, "a": 1.0 },
    { "t": 0.5, "r": 0.5, "g": 0.8, "b": 1.0, "a": 1.0 },
    { "t": 1.0, "r": 0.9, "g": 0.3, "b": 0.4, "a": 1.0 }
  ]
}
```

The backend validates that the value is a JSON array and silently drops any write that isn't. Stops need not be pre-sorted — the backend sorts by `t` on load — but sending them sorted is good practice.

### The five gradient param IDs

| Param ID | Controls |
|---|---|
| `water.color.spawn.gradient` | Color sampled at spawn from `colorSeed` (stable per-particle random) |
| `water.color.lifetime.gradient` | Color by age fraction (0 = just spawned, 1 = about to expire) |
| `water.color.velocity.gradient` | Color by speed between `speedMin` and `speedMax` |
| `water.color.direction.gradient` | Color by vertical motion (0 = upward, 1 = downward) |
| `water.color.collision.gradient` | Color during/after a wall impact (driven by collision energy) |

---

## `settingsManifest` entries

Every color param appears in the `settingsManifest` array inside the `paramSchema` message. The frontend should consume this array to build the color panel dynamically rather than hard-coding structure.

### Common manifest fields

| Field | Type | Description |
|---|---|---|
| `id` | string | Stable param ID (use for `setParam`) |
| `path` | string | Same as `id` |
| `scope` | string | `"water"` — only show in Water mode |
| `group` | string | Section grouping hint (see below) |
| `label` | string | Human-readable name |
| `category` | string | `"color"` for all color params |
| `categoryLabel` | string | `"Particle Color"` |
| `categoryOrder` | int | `25` — where this category appears among all categories |
| `order` | int | Sort order within the category |
| `control` | string | `"boolean"`, `"number"`, or `"gradient"` |
| `layout` | string | `"compact"` (inline) or `"full"` (full-width row) |
| `defaultValue` | any | Reset-to-default value |
| `placement` | string | `"modePanel"` — render inside the Water mode panel |
| `modes` | string[] | `["water"]` |
| `showWhen` | array | Conditional visibility rules (see below) |
| `min` / `max` / `step` | float | For `"number"` controls only |
| `description` | string | Optional tooltip text |

### Groups (section breakdown)

| `group` value | What it contains |
|---|---|
| `Color` | Master enable toggle (`water.color.enabled`) |
| `Color / Spawn` | Spawn influence enable, weight, variation, gradient |
| `Color / Lifetime` | Lifetime influence enable, weight, gradient |
| `Color / Speed` | Velocity influence enable, weight, speedMin, speedMax, gradient |
| `Color / Direction` | Direction influence enable, weight, gradient |
| `Color / Hue Rotation` | hueRotate.speed, hueRotate.amount |
| `Color / Noise` | Noise enable, weight, scale, speed, hueAmount, satAmount, briAmount |
| `Color / Collision` | Collision enable, weight, intensity, decay, gradient |

---

## `showWhen` dependency rules

The `showWhen` field uses the same structure as `dependsOn` elsewhere in the manifest — an array of condition objects. The frontend should hide (not disable) params when their condition is not met.

### Format

```json
"showWhen": [
  { "path": "water.color.enabled", "equals": true }
]
```

Multiple entries are AND-ed together.

### Dependency tree

```
water.color.enabled = true
  └── All color sub-sections visible

  water.color.spawn.enabled = true
    └── water.color.spawn.weight
    └── water.color.spawn.variation
    └── water.color.spawn.gradient

  water.color.lifetime.enabled = true
    └── water.color.lifetime.weight
    └── water.color.lifetime.gradient

  water.color.velocity.enabled = true
    └── water.color.velocity.weight
    └── water.color.velocity.speedMin
    └── water.color.velocity.speedMax
    └── water.color.velocity.gradient

  water.color.direction.enabled = true
    └── water.color.direction.weight
    └── water.color.direction.gradient

  water.color.hueRotate.speed (always visible when enabled)
  water.color.hueRotate.amount (always visible when enabled)

  water.color.noise.enabled = true
    └── water.color.noise.weight
    └── water.color.noise.scale
    └── water.color.noise.speed
    └── water.color.noise.hueAmount
    └── water.color.noise.satAmount
    └── water.color.noise.briAmount

  water.color.collision.enabled = true
    └── water.color.collision.weight
    └── water.color.collision.intensity
    └── water.color.collision.decay
    └── water.color.collision.gradient
```

---

## Full param inventory

### Booleans

| Param ID | Default | Label |
|---|---|---|
| `water.color.enabled` | `false` | Color System Enabled |
| `water.color.spawn.enabled` | `true` | Spawn Color Enabled |
| `water.color.lifetime.enabled` | `false` | Lifetime Color Enabled |
| `water.color.velocity.enabled` | `false` | Speed Color Enabled |
| `water.color.direction.enabled` | `false` | Direction Color Enabled |
| `water.color.noise.enabled` | `false` | Noise Color Enabled |
| `water.color.collision.enabled` | `false` | Collision Flash Enabled |

### Floats

| Param ID | Default | Min | Max | Step | Label |
|---|---|---|---|---|---|
| `water.color.spawn.weight` | 1.0 | 0 | 4 | 0.05 | Spawn Color Weight |
| `water.color.spawn.variation` | 0.5 | 0 | 1 | 0.01 | Spawn Variation |
| `water.color.lifetime.weight` | 0.5 | 0 | 4 | 0.05 | Lifetime Color Weight |
| `water.color.velocity.weight` | 0.5 | 0 | 4 | 0.05 | Speed Color Weight |
| `water.color.velocity.speedMin` | 0 | 0 | 1200 | 1 | Speed Min (sim px/s) |
| `water.color.velocity.speedMax` | 600 | 0 | 2400 | 1 | Speed Max (sim px/s) |
| `water.color.direction.weight` | 0.5 | 0 | 4 | 0.05 | Direction Color Weight |
| `water.color.hueRotate.speed` | 0 | -4 | 4 | 0.01 | Hue Rotation Speed |
| `water.color.hueRotate.amount` | 0 | 0 | 1 | 0.01 | Hue Rotation Amount |
| `water.color.noise.weight` | 0.5 | 0 | 4 | 0.05 | Noise Weight |
| `water.color.noise.scale` | 0.015 | 0.001 | 0.1 | 0.001 | Noise Scale |
| `water.color.noise.speed` | 0.1 | 0 | 4 | 0.01 | Noise Time Speed |
| `water.color.noise.hueAmount` | 0.5 | 0 | 1 | 0.01 | Noise Hue Shift |
| `water.color.noise.satAmount` | 0 | 0 | 1 | 0.01 | Noise Saturation Shift |
| `water.color.noise.briAmount` | 0.1 | 0 | 1 | 0.01 | Noise Brightness Shift |
| `water.color.collision.weight` | 0.8 | 0 | 4 | 0.05 | Collision Flash Weight |
| `water.color.collision.intensity` | 1.0 | 0 | 4 | 0.05 | Collision Intensity |
| `water.color.collision.decay` | 2.5 | 0.1 | 20 | 0.1 | Collision Energy Decay |

### Gradients

| Param ID | Label |
|---|---|
| `water.color.spawn.gradient` | Spawn Gradient |
| `water.color.lifetime.gradient` | Lifetime Gradient |
| `water.color.velocity.gradient` | Speed Gradient |
| `water.color.direction.gradient` | Direction Gradient |
| `water.color.collision.gradient` | Collision Gradient |

---

## Suggested panel layout

```
┌─ Particle Color ──────────────────────────┐
│ [●] Color System Enabled                  │
│                                           │
│ ▾ Spawn                                   │
│   [●] Enabled      Weight [████░] 1.0     │
│   Variation [██░░] 0.5                    │
│   [gradient editor: spawn gradient]       │
│                                           │
│ ▾ Lifetime                                │
│   [○] Enabled      Weight [██░░] 0.5      │
│   [gradient editor: lifetime gradient]    │
│                                           │
│ ▾ Speed                                   │
│   [○] Enabled      Weight [██░░] 0.5      │
│   Speed Min [0]    Speed Max [600]        │
│   [gradient editor: velocity gradient]    │
│                                           │
│ ▾ Direction                               │
│   [○] Enabled      Weight [██░░] 0.5      │
│   [gradient editor: direction gradient]   │
│                                           │
│ ▾ Hue Rotation                            │
│   Speed [░░░] 0    Amount [░░░] 0         │
│                                           │
│ ▾ Drift (Noise)                           │
│   [○] Enabled      Weight [██░░] 0.5      │
│   Scale [░░░]      Time Speed [░░░]       │
│   Hue [██░░]  Sat [░░░]  Bri [░░░]       │
│                                           │
│ ▾ Collision Flash                         │
│   [○] Enabled      Weight [███░] 0.8      │
│   Intensity [███░] Decay [███░░] 2.5      │
│   [gradient editor: collision gradient]   │
└───────────────────────────────────────────┘
```

### Gradient editor compound control spec

Each gradient control is a standalone compound widget. It must:

1. **Read** initial value from `paramSchema` → entry where `type === "gradient"`
2. **Display** colored stops on a horizontal track with draggable handles
3. **Edit** actions: add stop (click track), remove stop (right-click or drag off), drag position, pick color via color picker
4. **Commit** on each edit: send `setParam` with the full updated array (all stops, including unchanged ones)
5. **Not debounce below ~50 ms** — the backend is cheap to update and particles respond immediately
6. **Handle empty array** as "no gradient" — treat as white (the backend fallback)

Stop colors are **linear RGB 0–1**, not gamma-corrected sRGB. If your color picker returns hex/sRGB, convert before sending: `linear = (sRGB / 255) ^ 2.2` (approximate) or use proper sRGB→linear conversion.

---

## Preset roundtrip

Presets include all color params. The JSON keys used in preset files mirror the param IDs without the `water.color.` prefix:

| Preset JSON key | Corresponds to |
|---|---|
| `colorEnabled` | `water.color.enabled` |
| `colorSpawnEnabled` | `water.color.spawn.enabled` |
| `colorSpawnWeight` | `water.color.spawn.weight` |
| `colorSpawnVariation` | `water.color.spawn.variation` |
| `colorSpawnGradient` | `water.color.spawn.gradient` |
| `colorLifetimeEnabled` | `water.color.lifetime.enabled` |
| `colorLifetimeWeight` | `water.color.lifetime.weight` |
| `colorLifetimeGradient` | `water.color.lifetime.gradient` |
| `colorVelocityEnabled` | `water.color.velocity.enabled` |
| `colorVelocityWeight` | `water.color.velocity.weight` |
| `colorVelocitySpeedMin` | `water.color.velocity.speedMin` |
| `colorVelocitySpeedMax` | `water.color.velocity.speedMax` |
| `colorVelocityGradient` | `water.color.velocity.gradient` |
| `colorDirectionEnabled` | `water.color.direction.enabled` |
| `colorDirectionWeight` | `water.color.direction.weight` |
| `colorDirectionGradient` | `water.color.direction.gradient` |
| `colorHueSpeed` | `water.color.hueRotate.speed` |
| `colorHueAmount` | `water.color.hueRotate.amount` |
| `colorNoiseEnabled` | `water.color.noise.enabled` |
| `colorNoiseWeight` | `water.color.noise.weight` |
| `colorNoiseScale` | `water.color.noise.scale` |
| `colorNoiseSpeed` | `water.color.noise.speed` |
| `colorNoiseHue` | `water.color.noise.hueAmount` |
| `colorNoiseSat` | `water.color.noise.satAmount` |
| `colorNoiseBri` | `water.color.noise.briAmount` |
| `colorCollisionEnabled` | `water.color.collision.enabled` |
| `colorCollisionWeight` | `water.color.collision.weight` |
| `colorCollisionIntensity` | `water.color.collision.intensity` |
| `colorCollisionDecay` | `water.color.collision.decay` |
| `colorCollisionGradient` | `water.color.collision.gradient` |

When a preset is loaded the backend fires `paramChanged` for each scalar that changed. Gradient values are included in the next full `state` message (or the frontend can re-read from `paramSchema` after a preset load event, if the existing protocol sends one).

---

## Integration checklist

- [ ] Parse `type === "gradient"` entries from `paramSchema` and render gradient editors
- [ ] Send gradient `setParam` with the full stops array on every edit commit
- [ ] Implement `showWhen` conditional visibility (hide, not disable)
- [ ] Render `Particle Color` category when `scope === "water"` and experience mode is Water
- [ ] Handle `water.color.enabled = false` → collapse or grey-out all sub-sections
- [ ] Include gradient values in preset save payloads using the preset JSON key names above
- [ ] On preset load, re-fetch gradient values from the `state` message (scalars arrive via `paramChanged`)
- [ ] Color picker output: convert sRGB → linear before writing gradient stop `r/g/b` fields
- [ ] Default gradients: if `value` is `[]` (empty array), show a "no gradient set" placeholder and treat as white in preview

---

## What the backend does (for reference)

At draw time, for each active particle, the backend:

1. Checks if `water.color.enabled` is true; if not, uses the existing fixed cyan tint
2. Blends enabled influences (spawn seed, lifetime fraction, speed, direction) as a weighted normalized RGB sum
3. Applies noise modulation in HSB space using Perlin noise at the particle's sim-space position
4. Applies global hue rotation based on elapsed time
5. Multiplies by `brightnessMul` and applies the result as `ofColor` RGBA per particle
6. Alpha is always `highlightAlpha * particle.energy` — the color system does not change opacity

The **collision energy** field (`particle.collisionEnergy`) is a float that spikes to ~1 on impact and decays each frame at the rate set by `collision.decay`. The collision gradient is sampled at this value and blended into the output weighted by `collision.weight * collisionEnergy`.
