# WebSocket Corner Pinning API

All messages are JSON sent over the WebSocket connection. The ACK pattern is opt-in: include `requestId` in any message to receive a response.

---

## Coordinate System

All corner coordinates are **normalized floats in [0.0, 1.0]**, clamped server-side.

Corner index order:
```
[0] topLeft     [1] topRight
[3] bottomLeft  [2] bottomRight
```

Identity (default) quad:
```
topLeft:     {x: 0.0, y: 0.0}
topRight:    {x: 1.0, y: 0.0}
bottomRight: {x: 1.0, y: 1.0}
bottomLeft:  {x: 0.0, y: 1.0}
```

---

## Client → Server Messages

### `setProjectionCorner`
Update a single corner.

```json
{
  "type": "setProjectionCorner",
  "corner": "topLeft",
  "point": { "x": 0.05, "y": 0.02 },
  "requestId": "optional-string"
}
```

| Field    | Type   | Values                                           |
|----------|--------|--------------------------------------------------|
| `corner` | string | `topLeft` \| `topRight` \| `bottomRight` \| `bottomLeft` |
| `point.x`| float  | 0.0 – 1.0 (clamped)                             |
| `point.y`| float  | 0.0 – 1.0 (clamped)                             |

---

### `setProjectionCorners`
Update all four corners in a single atomic operation.

```json
{
  "type": "setProjectionCorners",
  "corners": {
    "topLeft":     { "x": 0.05, "y": 0.02 },
    "topRight":    { "x": 0.95, "y": 0.02 },
    "bottomRight": { "x": 0.95, "y": 0.98 },
    "bottomLeft":  { "x": 0.05, "y": 0.98 }
  },
  "requestId": "optional-string"
}
```

All four corners are required. Omitting any corner returns an error ACK.

---

### `resetProjection`
Reset all corners to the identity quad.

```json
{
  "type": "resetProjection",
  "requestId": "optional-string"
}
```

---

### `saveProjection`
Persist current corners to `projection_calibration.json` on disk.

```json
{
  "type": "saveProjection",
  "requestId": "optional-string"
}
```

---

### `setProjectionCalibration`
Toggle or explicitly set calibration mode (shows corner handles and grid overlay on the output window).

```json
{
  "type": "setProjectionCalibration",
  "enabled": true,
  "requestId": "optional-string"
}
```

Omitting `enabled` toggles the current state.

---

### `setProjectionGrid`
Show or hide the test grid overlay used for calibration.

```json
{
  "type": "setProjectionGrid",
  "enabled": true,
  "gridSize": 50,
  "requestId": "optional-string"
}
```

| Field      | Type    | Default | Notes                     |
|------------|---------|---------|---------------------------|
| `enabled`  | boolean | —       | Required                  |
| `gridSize` | integer | `50`    | Grid cell size in pixels  |

---

## Server → Client Messages

### ACK (response to `requestId`)
Sent only when the triggering message included a `requestId`.

Success:
```json
{
  "type": "ack",
  "requestId": "your-id",
  "success": true
}
```

Failure:
```json
{
  "type": "ack",
  "requestId": "your-id",
  "success": false,
  "error": "corner must be topLeft|topRight|bottomRight|bottomLeft"
}
```

---

### `projectionChanged` (broadcast)
Sent to **all connected clients** after any projection state change. This is the canonical state — always prefer this over local assumptions.

```json
{
  "type": "projectionChanged",
  "projection": {
    "corners": {
      "topLeft":     { "x": 0.0, "y": 0.0 },
      "topRight":    { "x": 1.0, "y": 0.0 },
      "bottomRight": { "x": 1.0, "y": 1.0 },
      "bottomLeft":  { "x": 0.0, "y": 1.0 }
    },
    "calibrationEnabled": false,
    "testGridEnabled": false,
    "gridSize": 50,
    "dirty": false
  }
}
```

| Field                | Type    | Notes                                        |
|----------------------|---------|----------------------------------------------|
| `corners`            | object  | All 4 corners, normalized coords             |
| `calibrationEnabled` | boolean | Whether corner handles are visible           |
| `testGridEnabled`    | boolean | Whether the test grid overlay is active      |
| `gridSize`           | integer | Grid cell size in pixels                     |
| `dirty`              | boolean | `true` if corners changed since last save    |

---

## Implementation Notes

- The warp is computed via a **16×16 bilinear mesh** (not a raw homography). Moving a corner bilinearly interpolates across the full grid, which reduces diagonal artifacts in steep perspective warps.
- `dirty: true` in `projectionChanged` means the current corners have not been written to disk — send `saveProjection` to persist.
- Coordinates are clamped to [0, 1] on the server; no need to clamp client-side, but do validate before sending to avoid confusing round-trip values.
- There is no `getProjection` request message — subscribe to `projectionChanged` to track state. The broadcast fires on connect for new clients (verify in `WebControlServer.cpp:broadcastProjectionChanged`).
