#!/bin/bash
# Build the frontend SPA and copy its output into bin/data/web/ for local
# (macOS) testing of the embedded HTTP server.
#
# The frontend source lives in a separate repo (fireplace-control-shell), not
# in this repo. Default path below is this machine's checkout; override with
# FRONTEND_DIR if it lives somewhere else (or on another machine — in that
# case, build there and copy bin/data/web/ over manually instead).
#
# Pi deployment does NOT go through this script: the frontend repo's own
# `npm run deploy:pi` rsyncs dist/ straight to the Pi's bin/data/web/,
# independent of this backend repo's deploy.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"

FRONTEND_DIR="${FRONTEND_DIR:-/Users/joseconchello/Desktop/My Documents/code/JoseConchello/apps/fireplace-control-shell}"

if [[ ! -d "$FRONTEND_DIR" ]]; then
	echo "Frontend repo not found at: $FRONTEND_DIR" >&2
	echo "Set FRONTEND_DIR to the correct checkout, e.g.:" >&2
	echo "  FRONTEND_DIR=/path/to/fireplace-control-shell scripts/copy_frontend_build.sh" >&2
	exit 1
fi

echo "Building frontend in $FRONTEND_DIR ..."
(cd "$FRONTEND_DIR" && npm run build)

DIST_DIR="$FRONTEND_DIR/dist"
if [[ ! -d "$DIST_DIR" ]]; then
	echo "Build did not produce $DIST_DIR" >&2
	exit 1
fi

DEST_DIR="$REPO_ROOT/bin/data/web"
mkdir -p "$DEST_DIR"
rsync -a --delete "$DIST_DIR/" "$DEST_DIR/"

echo "Copied $DIST_DIR -> $DEST_DIR"
