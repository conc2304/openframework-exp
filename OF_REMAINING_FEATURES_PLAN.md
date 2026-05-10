# OF Agent — Projection Mapping: Remaining Features Implementation Plan

**Source of truth:** `OF-projection-mapping-handoff.md` (frontend spec)  
**Replaces:** previous plan — this is the authoritative version.

---

## Gap Summary

| # | Gap | Type |
|---|---|---|
| 1 | `setProjectionCorners` accepts array but spec sends named keys | Wrong inbound schema |
| 2 | `setProjectionCorner` uses `index`/`x`/`y` but spec sends `corner`/`point` | Wrong inbound schema |
| 3 | `setProjectionCalibration` broadcasts `projectionCalibrationChanged`, not `projectionChanged` | Wrong outbound event |
| 4 | `setProjectionGrid` is not implemented at all | Missing feature |
| 5 | `projectionChanged.corners` is an array, spec requires named keys object | Wrong outbound format |
| 6 | `projectionChanged` field is `calibrating`, spec requires `calibrationEnabled` | Wrong field name |
| 7 | `projectionChanged` is missing `testGridEnabled` | Missing field |
| 8 | `projectionChanged` is missing `gridSize` | Missing field |
| 9 | `projectionChanged` is missing `dirty` | Missing field |
| 10 | On connect, `projectionChanged` is not sent as a standalone message | Missing behavior |

---

## Target wire format (from frontend spec)

### Outbound: `projectionChanged`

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
    "calibrationEnabled": true,
    "testGridEnabled": false,
    "gridSize": 50,
    "dirty": false
  }
}
```

### Inbound: `setProjectionCorners`

```json
{
  "type": "setProjectionCorners",
  "corners": {
    "topLeft":     { "x": 0.02, "y": 0.01 },
    "topRight":    { "x": 0.98, "y": 0.03 },
    "bottomRight": { "x": 0.97, "y": 0.99 },
    "bottomLeft":  { "x": 0.01, "y": 0.98 }
  }
}
```

### Inbound: `setProjectionCorner`

```json
{
  "type": "setProjectionCorner",
  "corner": "topLeft",
  "point": { "x": 0.02, "y": 0.01 }
}
```

### Inbound: `setProjectionGrid`

```json
{ "type": "setProjectionGrid", "enabled": true, "gridSize": 50 }
{ "type": "setProjectionGrid", "enabled": false }
```

---

## Implementation

### Step 1 — Add test grid state and dirty flag to `ProjectionMapper`

**`src/ProjectionMapper.h`** — add to `public:`:

```cpp
bool isCornersDirty() const { return cornersDirty_; }
void clearCornersDirty() { cornersDirty_ = false; }

bool isTestGridEnabled() const { return testGridEnabled_; }
int testGridGridSize() const { return testGridSize_; }
void setTestGrid(bool enabled, int gridSize = 50);
```

Add to `private:`:

```cpp
bool cornersDirty_ = false;
bool testGridEnabled_ = false;
int testGridSize_ = 50;
```

**`src/ProjectionMapper.cpp`**:

1. In `setCornerNormalized()` and `setAllCornersNormalized()` add `cornersDirty_ = true;`
2. In `save()` add `cornersDirty_ = false;`
3. In `resetCornersNormalized()` — do NOT set dirty (reset returns to saved defaults; treat as clean, or set dirty so the user can explicitly save the reset). Either is defensible — suggest `cornersDirty_ = true` so the frontend Save button stays active after a reset until explicitly saved.

Add the setter and draw helper:

```cpp
void ProjectionMapper::setTestGrid(bool enabled, int gridSize) {
    testGridEnabled_ = enabled;
    testGridSize_ = glm::max(gridSize, 4);
}
```

In `draw()`, after `warpGridMesh_.draw()` but still inside the calibrationMode block (or unconditionally — the grid is useful outside calibration mode too):

```cpp
if (testGridEnabled_) {
    drawTestGrid();
}
```

```cpp
void ProjectionMapper::drawTestGrid() {
    ofPushStyle();
    ofSetColor(255, 255, 0, 160);
    ofSetLineWidth(1.0f);
    const float w = static_cast<float>(ofGetWidth());
    const float h = static_cast<float>(ofGetHeight());
    const float stepX = static_cast<float>(testGridSize_);
    const float stepY = static_cast<float>(testGridSize_);
    for (float x = 0.f; x <= w + 0.5f; x += stepX)
        ofDrawLine(x, 0.f, x, h);
    for (float y = 0.f; y <= h + 0.5f; y += stepY)
        ofDrawLine(0.f, y, w, y);
    ofPopStyle();
}
```

Declare `drawTestGrid()` in `private:` of the header.

---

### Step 2 — Fix `buildProjectionJson()` to match frontend spec

**`src/WebControl/WebControlServer.cpp`** — replace `buildProjectionJson()`:

```cpp
ofJson WebControlServer::buildProjectionJson() const {
    if (!projectionMapper_) return ofJson::object();

    const auto corners = projectionMapper_->getCornersNormalized();
    // corners[0]=TL, [1]=TR, [2]=BR, [3]=BL
    ofJson cornersObj = {
        {"topLeft",     {{"x", corners[0].x}, {"y", corners[0].y}}},
        {"topRight",    {{"x", corners[1].x}, {"y", corners[1].y}}},
        {"bottomRight", {{"x", corners[2].x}, {"y", corners[2].y}}},
        {"bottomLeft",  {{"x", corners[3].x}, {"y", corners[3].y}}}
    };

    return {
        {"corners",           cornersObj},
        {"calibrationEnabled", projectionMapper_->isCalibrating()},
        {"testGridEnabled",    projectionMapper_->isTestGridEnabled()},
        {"gridSize",           projectionMapper_->testGridGridSize()},
        {"dirty",              projectionMapper_->isCornersDirty()}
    };
}
```

This single change fixes gaps 5, 6, 7, 8, 9 in the outbound format for both `projectionChanged` and `fullState`.

---

### Step 3 — Fix `handleSetProjectionCorner` to accept `corner`/`point` schema

**`src/WebControl/WebControlServer.cpp`** — replace `handleSetProjectionCorner()`:

```cpp
void WebControlServer::handleSetProjectionCorner(mg_connection * conn, const ofJson & root,
                                                  const std::string & requestId) {
    if (!projectionMapper_) {
        sendAck(conn, requestId, false, "Projection mapper not available");
        return;
    }

    // Map named corner to index (0=TL, 1=TR, 2=BR, 3=BL)
    static const std::unordered_map<std::string, int> kCornerIndex = {
        {"topLeft", 0}, {"topRight", 1}, {"bottomRight", 2}, {"bottomLeft", 3}
    };

    if (!root.contains("corner") || !root["corner"].is_string() ||
        !root.contains("point") || !root["point"].is_object() ||
        !root["point"].contains("x") || !root["point"]["x"].is_number() ||
        !root["point"].contains("y") || !root["point"]["y"].is_number()) {
        sendAck(conn, requestId, false, "Expected: corner (string), point.x, point.y");
        return;
    }

    const std::string name = root["corner"].get<std::string>();
    auto it = kCornerIndex.find(name);
    if (it == kCornerIndex.end()) {
        sendAck(conn, requestId, false, "corner must be topLeft|topRight|bottomRight|bottomLeft");
        return;
    }

    const float x = root["point"]["x"].get<float>();
    const float y = root["point"]["y"].get<float>();
    projectionMapper_->setCornerNormalized(it->second, x, y);
    broadcastProjectionChanged();
    sendAck(conn, requestId, true);
}
```

Add `#include <unordered_map>` at the top of the file if not already present.

---

### Step 4 — Fix `handleSetProjectionCorners` to accept named keys

**`src/WebControl/WebControlServer.cpp`** — replace `handleSetProjectionCorners()`:

```cpp
void WebControlServer::handleSetProjectionCorners(mg_connection * conn, const ofJson & root,
                                                   const std::string & requestId) {
    if (!projectionMapper_) {
        sendAck(conn, requestId, false, "Projection mapper not available");
        return;
    }

    if (!root.contains("corners") || !root["corners"].is_object()) {
        sendAck(conn, requestId, false, "corners must be object with topLeft/topRight/bottomRight/bottomLeft");
        return;
    }

    const ofJson & c = root["corners"];
    const std::array<const char *, 4> names = {"topLeft", "topRight", "bottomRight", "bottomLeft"};
    std::array<glm::vec2, 4> corners {};

    for (int i = 0; i < 4; ++i) {
        const char * name = names[static_cast<std::size_t>(i)];
        if (!c.contains(name) || !c[name].is_object() ||
            !c[name].contains("x") || !c[name]["x"].is_number() ||
            !c[name].contains("y") || !c[name]["y"].is_number()) {
            sendAck(conn, requestId, false,
                    std::string("Missing or invalid corner: ") + name);
            return;
        }
        corners[static_cast<std::size_t>(i)] = {
            glm::clamp(c[name]["x"].get<float>(), 0.f, 1.f),
            glm::clamp(c[name]["y"].get<float>(), 0.f, 1.f)
        };
    }

    projectionMapper_->setAllCornersNormalized(corners);
    broadcastProjectionChanged();
    sendAck(conn, requestId, true);
}
```

---

### Step 5 — Fix `setProjectionCalibration` to broadcast `projectionChanged`

**`src/WebControl/WebControlServer.cpp`** — replace the broadcast in `handleSetProjectionCalibration()`:

```cpp
// Replace:
broadcastJson({{"type", "projectionCalibrationChanged"},
               {"calibrating", projectionMapper_->isCalibrating()}});

// With:
broadcastProjectionChanged();
```

This also fixes gap 3 and satisfies the spec requirement that `projectionChanged` is sent after `setProjectionCalibration`.

---

### Step 6 — Add `setProjectionGrid` handler

**`src/WebControl/WebControlServer.h`** — add to `private:`:

```cpp
void handleSetProjectionGrid(struct mg_connection * conn, const ofJson & root, const std::string & requestId);
```

**`src/WebControl/WebControlServer.cpp`** — in `handleClientMessage()`, add before the unknown-type check:

```cpp
if (t == "setProjectionGrid") {
    handleSetProjectionGrid(conn, root, requestId);
    return;
}
```

Add the handler implementation:

```cpp
void WebControlServer::handleSetProjectionGrid(mg_connection * conn, const ofJson & root,
                                                const std::string & requestId) {
    if (!projectionMapper_) {
        sendAck(conn, requestId, false, "Projection mapper not available");
        return;
    }

    if (!root.contains("enabled") || !root["enabled"].is_boolean()) {
        sendAck(conn, requestId, false, "Missing enabled (boolean)");
        return;
    }

    const bool enabled = root["enabled"].get<bool>();
    const int gridSize = (root.contains("gridSize") && root["gridSize"].is_number())
                             ? root["gridSize"].get<int>() : 50;

    projectionMapper_->setTestGrid(enabled, gridSize);
    broadcastProjectionChanged();
    sendAck(conn, requestId, true);
}
```

---

### Step 7 — Send standalone `projectionChanged` on client connect

**`src/WebControl/WebControlServer.cpp`** — in `sendSchemaAndState()`:

```cpp
void WebControlServer::sendSchemaAndState(struct mg_connection * conn) {
    sendJson(conn, buildParamSchemaMessage(bindings_));
    sendJson(conn, buildFullStateMessage());
    // Frontend also expects a standalone projectionChanged on connect
    if (projectionMapper_) {
        sendJson(conn, {{"type", "projectionChanged"}, {"projection", buildProjectionJson()}});
    }
}
```

---

### Step 8 — Save after `saveProjection` broadcasts updated `dirty: false`

**`src/WebControl/WebControlServer.cpp`** — in `handleSaveProjection()`, after `save()`, broadcast the updated state:

```cpp
void WebControlServer::handleSaveProjection(mg_connection * conn, const std::string & requestId) {
    if (!projectionMapper_) {
        sendAck(conn, requestId, false, "Projection mapper not available");
        return;
    }
    projectionMapper_->save("projection_calibration.json");
    // dirty flag cleared by save() — broadcast so frontend can disable Save button
    broadcastProjectionChanged();
    sendAck(conn, requestId, true);
}
```

---

## Files changed summary

| File | Changes |
|---|---|
| `src/ProjectionMapper.h` | Add `cornersDirty_`, `testGridEnabled_`, `testGridSize_` fields and accessors |
| `src/ProjectionMapper.cpp` | Set `cornersDirty_` in setters; clear in `save()`; add `setTestGrid()`, `drawTestGrid()` |
| `src/WebControl/WebControlServer.h` | Add `handleSetProjectionGrid` declaration |
| `src/WebControl/WebControlServer.cpp` | Fix `buildProjectionJson()` (named corners, all fields); fix `handleSetProjectionCorner` (named schema); fix `handleSetProjectionCorners` (named schema); fix `handleSetProjectionCalibration` (send `projectionChanged`); add `handleSetProjectionGrid`; update `sendSchemaAndState` (send standalone `projectionChanged`); update `handleSaveProjection` (broadcast after save) |

---

## Gaps intentionally left for frontend to own

- `dirty` UI (Save button enable/disable) — frontend tracks from `projectionChanged.dirty`
- Corner drag handle rendering — frontend builds its own canvas UI
- Calibration overlay on physical display — already works via keyboard `c`, also via `setProjectionCalibration`
