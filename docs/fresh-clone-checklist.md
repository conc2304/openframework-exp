# Fresh-clone checklist

How to get from a fresh clone of this repo to a running local app on macOS.
Every step below was actually run against this machine on 2026-06-21 —
see the "Known missing pieces" section for what currently fails and why.

## Required layout

This app must live at:

```text
openFrameworks/apps/myApps/FireplaceWaterfall
```

relative to an openFrameworks checkout, because `Makefile`, `config.make`,
and `Project.xcconfig` all hardcode `OF_ROOT` / `OF_PATH = ../../..`. This is
the standard openFrameworks project layout, not something specific to this
app — do not change it. Verify with:

```bash
cd apps/myApps/FireplaceWaterfall
ls ../../../libs/openFrameworksCompiled   # must exist
```

## Required openFrameworks version

- This app was built and is verified against **openFrameworks 0.12.1**.
  Check on any machine with:
  ```bash
  grep OF_VERSION ../../../libs/openFrameworks/utils/ofConstants.h
  ```
- `Project.xcconfig` sets `CLANG_CXX_LANGUAGE_STANDARD = c++23` for the
  Xcode/macOS build. The Makefile path's macOS default is also
  `-std=c++2b` (c++23) per `config.osx.default.mk`, so macOS is
  consistent either way. On Linux (the Pi target), OF's own
  `config.linux.common.mk` caps the standard at c++20 (gcc ≥10) or lower
  depending on gcc version — it never requests c++23. This repo's source
  does not currently use any C++20/23-only language features (no
  `std::ranges`, concepts, `<=>`, etc.), so this mismatch is not a known
  blocker today, but re-check if new C++20/23 features are introduced.

## Required addons

Just one, per `addons.make`:

```text
ofxGui
```

It ships with core openFrameworks; no extra addon checkout is needed.

## Required runtime assets

| Path | Status after fresh clone | Notes |
|---|---|---|
| `bin/data/presets/*.json` | Committed (5 files) | Curated presets, force-tracked through `.gitignore`. |
| `bin/data/images/fireplace_mask.default.png` | Committed | Synthetic placeholder mask (vertical grout channels on white). Copy it to `fireplace_mask.png` to get a working, non-production mask. |
| `bin/data/images/fireplace_mask.png` | **Missing — you must add it** | The real mask. App runs without it (see below) but degrades to no-mask mode. |
| `bin/data/calibration.json`, `bin/data/projection_calibration.json` | Missing — generated at runtime | Installation-specific projector calibration. Never commit real values; the app creates sane defaults on first save (`s` key or `saveProjection` over the web UI). |
| `bin/data/projects/` | Empty dir, not yet wired on this branch | A `ProjectStore` feature exists on `feat/save-load-project` (commits `832fc58`, `85bdaa1`, `78580f4`) but is not merged into `growth`/`main` yet. Ignore this folder until that branch lands. |
| `bin/data/web/` | Missing — build it | See "Frontend SPA" below. |

### What happens if the mask is missing

`ImageMapProcessor::tryLoadAbs` (`src/ImageMaps/ImageMapProcessor.cpp`)
already handles this gracefully: it logs one warning —

```text
[warning] ImageMapProcessor: Mask missing at "<path>". App continues without
a mask; upload a new mask or press r to reload.
```

— and continues running with an empty mask (no particles spawn, no
collision geometry). No crash. To get a working simulation immediately:

```bash
cp bin/data/images/fireplace_mask.default.png bin/data/images/fireplace_mask.png
```

### What happens if `bin/data/web/` is missing

CivetWeb tolerates a missing `document_root`: the WebSocket API
(`ws://localhost:8080/ws`) still works, but every HTTP request for the SPA
returns 404. No crash.

## Frontend SPA (`bin/data/web/`)

The SPA source lives in a **separate repo**, `fireplace-control-shell`
(React 19 + MUI + Vite), not in this repo. Build and copy it in with:

```bash
scripts/copy_frontend_build.sh
```

This runs `npm run build` in the frontend repo and rsyncs `dist/` into
`bin/data/web/`. Default frontend path is hardcoded inside the script to
this machine's checkout; override with `FRONTEND_DIR=/path/to/repo` if it's
somewhere else. Verified working on 2026-06-21 (Vite build succeeded, files
copied).

Note: Pi deployment of the frontend does **not** go through this script or
through `scripts/deploy.sh`. The frontend repo has its own
`npm run deploy:pi`, which rsyncs `dist/` directly to the Pi over SSH,
independent of the backend deploy.

## Building on macOS

```bash
cd apps/myApps/FireplaceWaterfall
make Release -j4
make RunRelease
```

### Known blocker on this machine (verified 2026-06-21)

`make Release -j4` currently fails with:

```text
fatal error: 'map' file not found
```

Root cause: only **Xcode Command Line Tools** are installed
(`xcode-select -p` → `/Library/Developer/CommandLineTools`), not full
**Xcode.app**. openFrameworks' SDK auto-detection in
`libs/openFrameworksCompiled/project/osx/config.osx.default.mk` looks for
SDKs under `<xcode-select path>/Platforms/MacOSX.platform/Developer/SDKs`,
which is the Xcode.app layout. Command Line Tools ship their SDK at
`/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk` instead — a different
path the makefile's wildcard checks never match. As a result no
`-isysroot` resolves to a real SDK, and the libc++ headers (`<map>` etc.,
which CLT only ships inside the SDK, not in the toolchain's own
`usr/include`) can't be found. `xcodebuild -version` also fails on this
machine, confirming Xcode.app itself isn't installed, so building via
`FireplaceWaterfall.xcodeproj` is blocked the same way right now.

**This is a pre-existing openFrameworks 0.12.1 / macOS toolchain issue, not
something specific to this app.** Fix (not applied — changes system
toolchain state, needs your call):

```bash
# Install full Xcode from the App Store, then:
sudo xcode-select --switch /Applications/Xcode.app/Contents/Developer
```

After that, re-run `make Release -j4` (Makefile path) or open
`FireplaceWaterfall.xcodeproj` and build (Xcode path) — both should resolve
SDK headers correctly.

## Running on macOS

```bash
make RunRelease
```

Opens fullscreen at 1920x1080 (`src/main.cpp`). WebSocket/HTTP control
server listens on port 8080 once `ofApp::setup()` completes.

## Known missing pieces (as of this checklist)

- Full Xcode.app not installed on this Mac — build currently fails (see above).
- No real `fireplace_mask.png` committed (intentional — see placeholder above).
- `bin/data/web/` must be built locally via `scripts/copy_frontend_build.sh`.
- `bin/data/projects/` feature not yet merged into this branch.

## Expected failure modes and fixes

| Symptom | Cause | Fix |
|---|---|---|
| `fatal error: 'map' file not found` during `make` | CLT-only install, no Xcode.app | Install Xcode.app, `xcode-select --switch` to it |
| App runs but shows no particles/mask | No mask at `bin/data/images/fireplace_mask.png` | `cp bin/data/images/fireplace_mask.default.png bin/data/images/fireplace_mask.png`, or upload a real mask via the web UI |
| Browser at `localhost:8080` shows 404 | `bin/data/web/` missing | `scripts/copy_frontend_build.sh` |
| `scripts/deploy.sh` exits immediately with "Missing .../deploy.local.env" | No local deploy config | `cp scripts/deploy.example.env scripts/deploy.local.env` and fill in real values |
