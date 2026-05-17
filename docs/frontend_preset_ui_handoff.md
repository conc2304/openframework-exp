# Frontend Preset UI Handoff

Backend-verified. Document reflects actual behavior as of this implementation.

---

## 1. Backend Preset Support Summary

### Where presets live

Preset files are JSON documents stored in:

```
bin/data/presets/*.json
```

Each file is a flat JSON object containing metadata fields and parameter overrides. The backend discovers all `.json` files in that directory at startup.

### When they load

Presets are loaded from disk once at startup inside `reloadAssets()`, which is called in `ofApp::setup()`. They are also reloaded when the user triggers a manual reload (Shift+R in the desktop app). There is **no hot reload** while the app is running from the browser.

### Save / edit / delete from browser

**Not supported.** There is no API endpoint or WebSocket message for browser-side preset management at this time. Presets are authored on disk only.

### Thumbnails / previews

**Not supported.** The backend returns no screenshot, thumbnail URL, or parameter preview with preset metadata.

---

## 2. Preset Metadata Shape

Each preset in a `presets` array has this shape:

```ts
interface PresetSummary {
  id: string;           // stable identifier, matches presetId used in loadPreset
  label: string;        // human-readable name
  description?: string; // short sentence about the preset's visual character
  mode?: string;        // experience mode this preset is designed for
                        // values: "water" | "fire" | "tron" | "pacman" | "ant" | "ink"
  tags?: string[];      // optional descriptive tags
  piSafe?: boolean;     // true = suitable for Raspberry Pi (lower GPU cost)
                        // absent or false = may be too heavy for Pi
}
```

`piSafe` is omitted from the payload when false (treated as false if absent).

---

## 3. Initial State Payload

On WebSocket connect the backend immediately sends a `paramSchema` message followed by a `fullState` message. The `fullState` includes the current preset id and the full preset list:

```json
{
  "type": "fullState",
  "preset": "gentle-trickle",
  "presets": [
    {
      "id": "gentle-trickle",
      "label": "Gentle Trickle",
      "description": "Sparse, slow streams with high surface friction and subtle wetness trails.",
      "mode": "water",
      "tags": ["water", "calm"],
      "piSafe": true
    }
  ],
  "values": { "...": "..." },
  "activeMaskId": "default"
}
```

- `preset` is the id of the currently active preset, or `"(none)"` if no preset has been selected yet.
- `presets` always contains the full list of loaded presets (all modes).

---

## 4. `getPresets` Protocol

Use this to refresh the preset list at any time without requesting a full state.

**Request:**

```json
{
  "type": "getPresets",
  "requestId": "abc123"
}
```

**Response (two messages, in order):**

```json
{
  "type": "presets",
  "current": "gentle-trickle",
  "presets": [
    {
      "id": "gentle-trickle",
      "label": "Gentle Trickle",
      "description": "Sparse, slow streams with high surface friction and subtle wetness trails.",
      "mode": "water",
      "tags": ["water", "calm"],
      "piSafe": true
    },
    { "...": "..." }
  ]
}
```

```json
{
  "type": "ack",
  "requestId": "abc123",
  "ok": true
}
```

`current` is `"(none)"` if no preset has been loaded this session.

---

## 5. `loadPreset` Protocol

**Request:**

```json
{
  "type": "loadPreset",
  "requestId": "abc123",
  "presetId": "gentle-trickle"
}
```

**On success — two messages sent to all clients, then ack to requester:**

```json
{ "type": "presetLoaded", "presetId": "gentle-trickle" }
```

```json
{ "type": "ack", "requestId": "abc123", "ok": true }
```

**On failure (preset not found):**

```json
{ "type": "ack", "requestId": "abc123", "ok": false, "error": "Preset not found" }
```

No partial application happens on failure. Unknown parameter keys in a preset file are silently skipped.

---

## 6. Event Flow After `loadPreset`

This is the exact sequence observable by any connected WebSocket client when a preset is successfully loaded:

```
1.  client          → backend   loadPreset { presetId: "gentle-trickle" }

2.  backend (sync)              applies preset parameters to control surface
                                restarts simulation (particles, water, wetness cleared)
                                current preset id updated to "gentle-trickle"

3.  backend         → ALL       { type: "presetLoaded", presetId: "gentle-trickle" }
4.  backend         → requester { type: "ack", requestId: "abc123", ok: true }

5.  (next frame)
    backend         → ALL       { type: "paramChanged", id: "spawnRate", value: 28 }
    backend         → ALL       { type: "paramChanged", id: "gravity",   value: 280 }
    ...                         (one message per changed parameter)
```

**Important:** `paramChanged` messages are batched to the next update frame (~16 ms), not sent inline with the `presetLoaded`/`ack` pair.

### Simulation restart behavior

Loading a preset **intentionally clears the simulation state** (particles, wetness buffer, water field) so the new parameters take effect from a clean slate. This does NOT trigger a `simulationReset` broadcast — only `presetLoaded` is sent. The frontend should treat the visual reset as expected behavior and does not need to handle it separately.

### Keeping `preset` state current

All three of these should agree after a successful load:

| Source | Field |
|---|---|
| `fullState` (on connect / `getState`) | `preset` |
| `presets` response | `current` |
| broadcast event | `presetLoaded.presetId` |

The frontend should update its tracked current preset id from any of these sources.

---

## 7. Frontend Filtering Guidance

- **Show by mode:** filter `presets` array by `mode === activeMode` to display only relevant presets for the current experience.
- **Global presets:** presets with no `mode` field (or `mode === ""`) should be shown regardless of active mode.
- **Cross-mode presets:** presets whose `mode` does not match the current experience can be hidden or shown in a secondary section — they will still apply cleanly, but the visual result may not match the preset's intent.
- **No confirmation required** before applying a preset. The simulation resets on every preset change by design.
- **Pi-safe filtering:** optionally expose a toggle to show only `piSafe: true` presets if the device is a Raspberry Pi.

---

## 8. Seed Presets

Five water presets ship with the backend. All have `mode: "water"`.

| ID | Label | Description | Tags | piSafe |
|---|---|---|---|---|
| `gentle-trickle` | Gentle Trickle | Sparse, slow streams with high surface friction and subtle wetness trails. | water, calm | ✓ |
| `heavy-waterfall` | Heavy Waterfall | Dense, fast-moving flow with strong downward momentum and visible streams. | water, intense | ✓ |
| `glowing-trails` | Glowing Trails | Bright water with strong glow, large highlights, and colorful spawn variation. | water, glow, colorful | ✗ |
| `pooling-spillover` | Pooling Spillover | Emphasizes wetness accumulation, pool formation, and field-driven lateral flow. | water, pools, wetness | ✓ |
| `abstract-neon` | Abstract Neon | High-intensity colorful mode with noise-driven hue variation, collision sparks, and strong glow. | water, neon, colorful, glow | ✗ |

Files are located at `bin/data/presets/<id>.json`.

---

## 9. Known Limitations

- **No browser save/edit/delete.** Preset files must be edited on disk.
- **No thumbnails or previews.** No screenshot URL or parameter summary is included in the preset metadata.
- **No hot reload.** Adding or editing a preset file requires restarting the backend app (or triggering Shift+R manually).
- **No per-preset value preview.** The frontend cannot query what a preset would change before applying it.
- **No preset authored for non-water modes.** The five seed presets are all `mode: "water"`. Fire, Tron, Pacman, Ant, and Ink presets are not included yet — the infrastructure supports them.
- **No `paramSchema` changes on load.** The parameter schema stays fixed; preset application only changes values.

---

## 10. Recommended Frontend UX

### Placement

Add a **Presets** section inside the Scene tab (or as its own tab), above or adjacent to the mode selector.

### Layout

Display presets as a **card list or grid** with:
- **Label** (large, prominent)
- **Description** (1 line, muted)
- **Tags** as small chips
- **Pi-safe badge** when `piSafe === true`
- **Active indicator** (highlight border or checkmark) on the currently loaded preset

### Behavior

- Filter the list to show presets matching `mode === currentMode` by default
- Tapping/clicking a preset card sends `loadPreset { presetId }` immediately — no confirmation dialog needed
- Listen for `presetLoaded` to update the active indicator across all connected clients
- On connect, initialize the active preset from `fullState.preset`
- On `getState` response, re-sync from `preset` field

### State machine

```
idle
  └── user taps card → send loadPreset → wait for ack/presetLoaded
        ├── ack ok + presetLoaded received → update active, return to idle
        └── ack ok=false                  → show error toast, return to idle
```

### Additional UX notes

- The `paramChanged` stream that follows a preset load will update any live parameter sliders in the UI automatically if they listen to `paramChanged`.
- There is no need to re-request `getState` or `getPresets` after loading — the `presetLoaded` broadcast carries the new preset id, and individual `paramChanged` events carry updated values.
- If the user switches experience modes, re-filter the preset list by the new mode. The current preset does not change when the mode changes.
