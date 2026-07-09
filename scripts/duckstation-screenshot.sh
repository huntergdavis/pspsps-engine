#!/usr/bin/env bash
# Capture a DuckStation framebuffer screenshot via its built-in F10 hotkey and
# copy the resulting PNG to a destination path.
#
# Usage: ./scripts/duckstation-screenshot.sh [dest.png]
#   Defaults dest to ./ds-shot.png. DuckStation must already be running (launch
#   with ./scripts/run-duckstation.sh). Works on this KDE/Wayland box because
#   DuckStation writes the shot to disk itself (no screen grab needed); we only
#   send the F10 key to its XWayland window with xdotool.
set -euo pipefail

DEST="${1:-$PWD/ds-shot.png}"
SHOTDIR="$HOME/.local/share/duckstation/screenshots"
DISPLAY="${DISPLAY:-:0}"; export DISPLAY

# Match the main emulator window (title "DuckStation <ver>"), falling back to the
# game-titled window. (Correct xdotool order: options before the pattern.)
win="$(xdotool search --name 'DuckStation [0-9]' | tail -1 || true)"
[ -z "$win" ] && win="$(xdotool search --name 'pspsps' | tail -1 || true)"
if [ -z "$win" ]; then
    echo "ERROR: no DuckStation window found (is it running?)." >&2
    exit 1
fi

before="$(ls -1 "$SHOTDIR" 2>/dev/null | wc -l)"
# Activate then send F10 (key by window works even unfocused on most WMs; the
# activate improves reliability under KWin).
xdotool windowactivate --sync "$win" 2>/dev/null || true
xdotool key --window "$win" F10 2>/dev/null || xdotool key F10

# Wait for a new PNG to appear.
for _ in $(seq 1 20); do
    sleep 0.3
    now="$(ls -1 "$SHOTDIR" 2>/dev/null | wc -l)"
    if [ "$now" -gt "$before" ]; then
        latest="$(ls -t "$SHOTDIR"/*.png | head -1)"
        # wait for the file to finish being written (size stable two reads apart)
        prev=-1
        for _ in $(seq 1 20); do
            sz="$(stat -c %s "$latest" 2>/dev/null || echo 0)"
            [ "$sz" = "$prev" ] && [ "$sz" -gt 0 ] && break
            prev="$sz"; sleep 0.2
        done
        cp "$latest" "$DEST"
        echo "captured: $DEST (from $latest, ${sz} bytes)"
        exit 0
    fi
done
echo "ERROR: no new screenshot appeared in $SHOTDIR after F10." >&2
exit 1
