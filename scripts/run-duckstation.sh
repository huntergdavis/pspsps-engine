#!/usr/bin/env bash
# Launch the built pspsps CD image in DuckStation, booted straight to the game.
#
# Usage: ./scripts/run-duckstation.sh [path/to/image.cue]
#   Defaults to ./pspsps.cue. Build it first with ./scripts/make-cd-image.sh.
#   Override the emulator with DUCKSTATION=/path/to/DuckStation.AppImage.
set -euo pipefail

cd "$(dirname "$0")/.."

DUCKSTATION="${DUCKSTATION:-$HOME/.local/bin/DuckStation-x64.AppImage}"
CUE="${1:-$PWD/pspsps.cue}"
LOG="${TMPDIR:-/tmp}/pspsps-duckstation.log"

if [ ! -x "$DUCKSTATION" ]; then
    echo "ERROR: DuckStation not found/executable at $DUCKSTATION (set DUCKSTATION=...)." >&2
    exit 1
fi
if [ ! -f "$CUE" ]; then
    echo "ERROR: CD image '$CUE' not found; run ./scripts/make-cd-image.sh first." >&2
    exit 1
fi

# Kill stale instances first. Two live DuckStations don't just leave the
# frontend in its menu — each runs a full emulator, so orphaned/duplicate
# instances peg the CPU (and the compositor compositing them). Match the exact
# process name and the AppImage path, NOT a loose substring (a loose `-f
# DuckStation-x64` also matches this script's own shell and other commands).
pkill -9 -x 'DuckStation-x64' 2>/dev/null || true         # the emulator binary
pkill -9 -f 'DuckStation-x64[.]AppImage' 2>/dev/null || true  # the AppRun wrapper
sleep 1

# On KDE Wayland this AppImage is much cheaper through XWayland than through
# Qt's native Wayland platform, especially while screen capture is active.
export QT_QPA_PLATFORM="${QT_QPA_PLATFORM:-xcb}"

# setsid detaches it into its own session so it survives the launching shell (a
# plain `nohup ... &` gets reaped when the parent command returns under some
# harnesses). -fastboot skips the BIOS animation; -batch boots the disc straight
# to the game and -fullscreen fills the screen.
setsid "$DUCKSTATION" -fastboot -fullscreen -batch "$CUE" >"$LOG" 2>&1 &
disown 2>/dev/null || true

# Confirm it actually stayed up.
for _ in $(seq 1 15); do
    sleep 1
    if ps -eo comm | grep -qi duckstation; then
        echo "DuckStation running: $CUE (log: $LOG)"
        exit 0
    fi
done

echo "ERROR: DuckStation did not stay running; see $LOG" >&2
exit 1
