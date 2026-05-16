# SpawnConfig

## Overview

`SpawnConfig` is a thread-safe persistence layer for named particle spawn configurations. Each configuration describes a set of custom spawn regions (polygons/zones) that override the default top-band spawn channels derived from the mask image. Configs are scoped per mask ID and stored as JSON files on disk.

## Files

- **`SpawnConfigManager.h`** — Class declaration: four public CRUD operations plus private file I/O helpers; uses `std::mutex` for thread safety.
- **`SpawnConfigManager.cpp`** — Implementation: upsert/delete by ID, JSON array persistence under `data/spawn-configs/<maskId>.json`.

## Key Concepts

- **Mask-scoped storage** — Configs are namespaced by `maskId` (a string identifying the active mask image). Each mask gets its own JSON file at `data/spawn-configs/<maskId>.json`.
- **Schema-agnostic persistence** — The manager stores and retrieves raw `ofJson` blobs verbatim. The only field it inspects is `"id"` (string) for upsert/delete identity; all other fields (`"name"`, `"regions"`, `"useDefaultTopSpawn"`, etc.) are opaque to the manager.
- **Thread safety** — Every public method acquires a `std::mutex` lock before touching the file. This is required because the HTTP server (`WebControlServer`) calls these methods from its own thread.
- **Upsert semantics** — `saveConfig` replaces an existing entry with a matching `id` in-place, or appends if not found. The full array is rewritten on every save.

## Integration

- **`WebControlServer`** holds a `SpawnConfigManager*` and routes the HTTP endpoint `GET|POST|DELETE /api/spawn-configs/**` to it. On a `POST` to the activate sub-route, the server sets `pendingSpawnConfigId_` and fires the `onSpawnConfigActivate_` callback on the main thread during its next `update()` tick.
- **`ofApp`** owns the `SpawnConfigManager` instance (`spawnConfigManager_`) and passes it to `WebControlServer::setup()`. It registers `onSpawnConfigActivate` as a lambda that calls `ofApp::onSpawnConfigActivate(maskId, configId)`.
- **`ofApp::onSpawnConfigActivate`** calls `spawnConfigManager_.getConfig(maskId, configId)`, extracts `"regions"` and `"useDefaultTopSpawn"` from the returned JSON, then calls `imageMaps.rebuildSpawnRegions()` and `particles.setSpawnRegions()` to apply the config to the live simulation.
- **`ImageMapProcessor`** and **`ParticleSystem`** are the downstream consumers; `SpawnConfig` itself has no dependency on them.
