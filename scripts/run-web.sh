#!/usr/bin/env bash
# Serve the public Zoomies player against this checkout's current BIN/CUE.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(dirname "$SCRIPT_DIR")"
WEB_REPO="${ZOOMIES_WEB_REPO:-$HOME/workspace/zoomies}"

if [[ ! -f "$PROJECT_DIR/pspsps.bin" || ! -f "$PROJECT_DIR/pspsps.cue" ]]; then
    echo "ERROR: build pspsps.bin and pspsps.cue before starting the web player." >&2
    exit 1
fi
if [[ ! -x "$WEB_REPO/scripts/serve-local.py" ]]; then
    echo "ERROR: Zoomies web server not found at $WEB_REPO/scripts/serve-local.py" >&2
    exit 1
fi

exec "$WEB_REPO/scripts/serve-local.py" --disc "$PROJECT_DIR/pspsps.bin" "$@"
