#!/usr/bin/env bash
# Install Zoomies cover art for DuckStation without replacing a custom cover.
set -euo pipefail

cd "$(dirname "$0")/.."

SOURCE="${ZOOMIES_COVER_SOURCE:-$PWD/assets/branding/Zoomies-cover.png}"
DATA_DIR="${DUCKSTATION_DATA_DIR:-${XDG_DATA_HOME:-$HOME/.local/share}/duckstation}"
DEST_DIR="${DUCKSTATION_COVER_DIR:-$DATA_DIR/covers}"
DEST="$DEST_DIR/ZOOM-00001.png"

if [[ ! -f "$SOURCE" ]]; then
    echo "ERROR: Zoomies cover not found: $SOURCE" >&2
    exit 1
fi
if [[ -e "$DEST" ]]; then
    echo "DuckStation cover already present; left unchanged: $DEST"
    exit 0
fi

mkdir -p "$DEST_DIR"
install -m 0644 "$SOURCE" "$DEST"
echo "Installed DuckStation cover: $DEST"
