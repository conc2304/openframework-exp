#!/bin/bash
# Sync this repo to a Pi-like Linux target and rebuild it there.
#
# Configure via scripts/deploy.local.env (gitignored, never committed):
#   cp scripts/deploy.example.env scripts/deploy.local.env
#   edit scripts/deploy.local.env
#
# Usage:
#   scripts/deploy.sh             # sync + build on the target
#   scripts/deploy.sh --dry-run   # print the resolved commands, do nothing
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"

DRY_RUN=0
if [[ "${1:-}" == "--dry-run" ]]; then
	DRY_RUN=1
fi

ENV_FILE="$SCRIPT_DIR/deploy.local.env"
if [[ ! -f "$ENV_FILE" ]]; then
	echo "Missing $ENV_FILE" >&2
	echo "Run: cp scripts/deploy.example.env scripts/deploy.local.env, then edit it." >&2
	exit 1
fi
# shellcheck disable=SC1090
source "$ENV_FILE"

: "${REMOTE_USER:?REMOTE_USER not set in $ENV_FILE}"
: "${REMOTE_HOST:?REMOTE_HOST not set in $ENV_FILE}"
: "${REMOTE_PATH:?REMOTE_PATH not set in $ENV_FILE}"
: "${MAKE_JOBS:=4}"

RSYNC_CMD=(rsync -avz --no-times --delete
	--exclude bin/
	--exclude obj/
	--exclude .git/
	--exclude .claude/
	"$REPO_ROOT/"
	"$REMOTE_USER@$REMOTE_HOST:$REMOTE_PATH/")
SSH_BUILD_CMD=(ssh "$REMOTE_USER@$REMOTE_HOST" "cd $REMOTE_PATH && make -j$MAKE_JOBS")

if [[ "$DRY_RUN" == "1" ]]; then
	echo "Resolved source: $REPO_ROOT"
	echo "Resolved target: $REMOTE_USER@$REMOTE_HOST:$REMOTE_PATH"
	echo
	echo "Would run:"
	printf '  %q' "${RSYNC_CMD[@]}"; echo
	printf '  %q' "${SSH_BUILD_CMD[@]}"; echo
	exit 0
fi

echo "Syncing source to $REMOTE_USER@$REMOTE_HOST:$REMOTE_PATH ..."
"${RSYNC_CMD[@]}"

echo "Building on target ..."
"${SSH_BUILD_CMD[@]}"

echo "Done!"
