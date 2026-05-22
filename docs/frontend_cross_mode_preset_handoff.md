# Frontend Handoff: Cross-Mode Preset Loading

Backend-verified. Reflects actual implementation in `WebControlServer.cpp`.

---

## 1. Summary

`loadPreset` now accepts an optional `switchMode` flag. When `true` and the preset has a `mode` field that differs from the current active mode, the backend switches the experience mode first, then applies the preset parameters. All existing `loadPreset` calls without `switchMode` behave exactly as before.

---

## 2. Updated Request Shape

```ts
interface LoadPresetRequest {
  type: 'loadPreset';
  requestId?: string;
  presetId: string;
  switchMode?: boolean;  // NEW — omit or false = preserve old behavior
}
```

---

## 3. Updated `presetLoaded` Shape

```ts
interface PresetLoadedMessage {
  type: 'presetLoaded';
  presetId: string;
  mode?: string;        // present when preset has a mode field; absent otherwise
  switchedMode?: boolean; // present and true only when mode was actually changed
}
```

`switchedMode` is **omitted** when false — absence means no mode change occurred.

`mode` is **omitted** when the preset has no `mode` field.

---

## 4. Event Ordering

### Same-mode preset load (`switchMode: true`, preset mode matches current)

```
client → backend   loadPreset { presetId: "gentle-trickle", switchMode: true }

backend            finds preset metadata, mode="water"
                   current mode is already "water" → no switch

backend → ALL      { type: "presetLoaded", presetId: "gentle-trickle", mode: "water" }
backend → req      { type: "ack", requestId: "...", ok: true }

(next frame)
backend → ALL      { type: "paramChanged", id: "spawnRate", value: 28 }
backend → ALL      { type: "paramChanged", id: "gravity",   value: 280 }
...
```

### Cross-mode preset load (`switchMode: true`, preset mode differs)

```
client → backend   loadPreset { presetId: "ember-storm", switchMode: true }

backend            finds preset metadata, mode="fire"
                   current mode is "water" → switch needed
                   sets experienceMode → "fire" in router (marks as changed)
                   applies fire preset parameters
                   restarts simulation (particles, water, wetness cleared)

backend → ALL      { type: "presetLoaded", presetId: "ember-storm", mode: "fire", switchedMode: true }
backend → req      { type: "ack", requestId: "...", ok: true }

(same frame, after message processing)
                   ofApp detects experienceMode change → calls setExperienceMode(Fire)
                   active experience mode entity reset

(next frame)
backend → ALL      { type: "paramChanged", id: "experienceMode", value: "fire" }
backend → ALL      { type: "paramChanged", id: "fireSpawnRate", value: 140 }
...
```

**Key timing note:** `presetLoaded` and `ack` arrive before any `paramChanged`. The frontend should update the active preset indicator from `presetLoaded.presetId` and the active mode from the subsequent `paramChanged { id: "experienceMode" }`, not from `presetLoaded.mode` directly — both will eventually agree but `paramChanged` is the canonical mode-change signal already used for all other mode changes.

### No `switchMode` (or `switchMode: false`)

```
client → backend   loadPreset { presetId: "ember-storm" }

backend            applies preset in current mode; mode is NOT changed
                   even if preset.mode differs from current mode

backend → ALL      { type: "presetLoaded", presetId: "ember-storm", mode: "fire" }
backend → req      { type: "ack", requestId: "...", ok: true }

(next frame)
backend → ALL      paramChanged for preset params only; no experienceMode change
```

### Preset with no `mode` field, `switchMode: true`

```
client → backend   loadPreset { presetId: "my-preset", switchMode: true }

backend            preset has no mode field → no switch, apply in current mode

backend → ALL      { type: "presetLoaded", presetId: "my-preset" }
                   (no mode or switchedMode fields)
backend → req      { type: "ack", requestId: "...", ok: true }
```

---

## 5. Frontend Recommendation

### Default behavior

Show presets filtered to the current active mode. Use `fullState.presets` (or `getPresets`) and filter by `preset.mode === currentMode`. Presets with no `mode` field should appear in all mode views.

### "Browse All Modes" view

When the user opens a browse-all view, show all presets grouped by mode. When the user selects a preset from a different mode, send:

```json
{
  "type": "loadPreset",
  "requestId": "...",
  "presetId": "ember-storm",
  "switchMode": true
}
```

### Loading feedback

For cross-mode loads, show feedback before the ack arrives:

```
Switching to Fire → Ember Storm…
```

Derive this from the preset's metadata in `fullState.presets` (which you already have). You know it's cross-mode if `preset.mode !== currentMode`.

### Updating state from events

| What to update | Source |
|---|---|
| Active preset indicator | `presetLoaded.presetId` |
| Active mode indicator | `paramChanged { id: "experienceMode" }` (next frame after cross-mode load) |
| Preset list re-filter | On `paramChanged { id: "experienceMode" }`, re-filter visible presets |

Do not rely on `presetLoaded.mode` to update mode state — use the existing `paramChanged` path you already handle for all mode changes.

### State machine

```
idle
  └── user taps preset card
        ├── same mode  → send loadPreset (switchMode optional)
        └── diff mode  → send loadPreset { switchMode: true }
              → show "Switching to <Mode> → <Label>…"
              → on presetLoaded: update active preset
              → on paramChanged(experienceMode): update active mode, re-filter list
              → return to idle
```

---

## 6. Error Handling

All errors are returned via `ack { ok: false, error: "..." }`. No partial state change happens.

| Scenario | `error` value |
|---|---|
| Preset not found | `"Preset not found"` |
| `switchMode: true`, preset mode is not a valid value | `"Preset has invalid mode: <value>"` |
| `switchMode: true`, internal mode binding unavailable | `"Failed to switch mode"` |
| Preset manager not initialized | `"Preset manager not available"` |

If `ack.ok === false`, the mode and preset state are unchanged.

**Atomicity note:** Mode switch and preset application happen in sequence, not as a true transaction. If `loadPreset` fails after the mode switch (not possible in normal operation since metadata lookup guarantees existence, but worth noting), the mode switch will have already happened. In practice this cannot occur because the preset existence check runs before any state change.

---

## 7. Backward Compatibility

Old calls without `switchMode` work identically to before:

```json
{ "type": "loadPreset", "requestId": "x", "presetId": "gentle-trickle" }
```

- Mode is never changed.
- `presetLoaded` now includes a `mode` field when the preset has one (new field, existing listeners that only read `presetId` are unaffected).
- `switchedMode` is absent (falsy) in this path.

---

## 8. Testing Notes

| Scenario | Request | Expected `presetLoaded` | Expected ack |
|---|---|---|---|
| Same-mode, switchMode: true | `{ presetId: "gentle-trickle", switchMode: true }` (in water mode) | `{ presetId: "gentle-trickle", mode: "water" }` | `ok: true` |
| Cross-mode, switchMode: true | `{ presetId: "ember-storm", switchMode: true }` (in water mode) | `{ presetId: "ember-storm", mode: "fire", switchedMode: true }` | `ok: true` |
| No switchMode | `{ presetId: "ember-storm" }` (in water mode) | `{ presetId: "ember-storm", mode: "fire" }` | `ok: true`, mode unchanged |
| Invalid preset | `{ presetId: "does-not-exist", switchMode: true }` | — | `ok: false, error: "Preset not found"` |
| Invalid mode in preset | `{ presetId: "bad-mode-test", switchMode: true }` (preset has `mode: "not-a-mode"`) | — | `ok: false, error: "Preset has invalid mode: not-a-mode"` |
| Preset with no mode, switchMode: true | `{ presetId: "no-mode-preset", switchMode: true }` | `{ presetId: "no-mode-preset" }` (no mode/switchedMode) | `ok: true`, mode unchanged |

After a successful cross-mode load, verify:
- `fullState.preset` matches `presetLoaded.presetId`
- `paramChanged { id: "experienceMode" }` arrives on the next frame with the new mode value
- The backend active mode (`fullState.values.experienceMode`) matches the preset's mode
