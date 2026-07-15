#!/usr/bin/env bash
# Launch the built Zoomies CD image in DuckStation, booted straight to the game.
#
# Usage: ./scripts/run-duckstation.sh [path/to/image.cue]
#   Defaults to ./Zoomies.cue. Build it first with ./scripts/make-cd-image.sh.
#   Override the emulator with DUCKSTATION=/path/to/DuckStation.AppImage.
set -euo pipefail

cd "$(dirname "$0")/.."

DUCKSTATION="${DUCKSTATION:-$HOME/.local/bin/DuckStation-x64.AppImage}"
CUE="${1:-$PWD/Zoomies.cue}"
LOG="${TMPDIR:-/tmp}/zoomies-duckstation.log"

migrate_memory_card_copy() {
    local old_path="$1"
    local new_path="$2"

    if [[ -f "$old_path" && ! -e "$new_path" ]]; then
        cp -p -- "$old_path" "$new_path"
        echo "Copied legacy DuckStation memory card to: $new_path"
    fi
}

if [ ! -x "$DUCKSTATION" ]; then
    echo "ERROR: DuckStation not found/executable at $DUCKSTATION (set DUCKSTATION=...)." >&2
    exit 1
fi
if [ ! -f "$CUE" ]; then
    echo "ERROR: CD image '$CUE' not found; run ./scripts/make-cd-image.sh first." >&2
    exit 1
fi

# Native PS1 CD images have no discoverable high-resolution cover metadata.
# Seed DuckStation's serial-keyed external cover once, without replacing art
# the player may already have chosen.
if ! ./scripts/install-duckstation-cover.sh; then
    echo "WARNING: could not install the optional DuckStation cover." >&2
fi

# DuckStation's per-title and per-serial card modes key their host-side files
# from the disc identity. Keep the old card untouched and seed the new identity
# only when it does not already have a card.
DUCKSTATION_DATA_DIR="${DUCKSTATION_DATA_DIR:-${XDG_DATA_HOME:-$HOME/.local/share}/duckstation}"
DUCKSTATION_MEMCARD_DIR="${DUCKSTATION_MEMCARD_DIR:-$DUCKSTATION_DATA_DIR/memcards}"
if [[ -d "$DUCKSTATION_MEMCARD_DIR" ]]; then
    migrate_memory_card_copy \
        "$DUCKSTATION_MEMCARD_DIR/pspsps_1.mcd" \
        "$DUCKSTATION_MEMCARD_DIR/Zoomies_1.mcd"
    migrate_memory_card_copy \
        "$DUCKSTATION_MEMCARD_DIR/PSPSPSEXE_1.mcd" \
        "$DUCKSTATION_MEMCARD_DIR/ZOOM-00001_1.mcd"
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
