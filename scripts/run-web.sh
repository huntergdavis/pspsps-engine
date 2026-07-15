#!/usr/bin/env bash
# Serve the public Zoomies player against this checkout's current BIN/CUE.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(dirname "$SCRIPT_DIR")"
WEB_REPO="${ZOOMIES_WEB_REPO:-$HOME/workspace/zoomies}"

if [[ ! -f "$PROJECT_DIR/Zoomies.bin" || ! -f "$PROJECT_DIR/Zoomies.cue" ]]; then
    echo "ERROR: build Zoomies.bin and Zoomies.cue before starting the web player." >&2
    exit 1
fi
if [[ ! -x "$WEB_REPO/scripts/serve-local.py" ]]; then
    echo "ERROR: Zoomies web server not found at $WEB_REPO/scripts/serve-local.py" >&2
    exit 1
fi

exec "$WEB_REPO/scripts/serve-local.py" --disc "$PROJECT_DIR/Zoomies.bin" "$@"
