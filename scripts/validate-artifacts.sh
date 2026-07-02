#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/.."

require_file() {
    local path="$1"
    if [ ! -f "$path" ]; then
        echo "missing artifact: $path" >&2
        exit 1
    fi
    if [ ! -s "$path" ]; then
        echo "empty artifact: $path" >&2
        exit 1
    fi
}

require_text() {
    local pattern="$1"
    local path="$2"
    if ! grep -q "$pattern" "$path"; then
        echo "expected '$pattern' in $path" >&2
        exit 1
    fi
}

require_file build-ps1/pspsps.exe
require_file pspsps.bin
require_file pspsps.cue

require_text "PSPSPS.EXE" config/ps1/SYSTEM.CNF
require_text "PSPSPS.EXE" config/ps1/cd_layout.xml

if [ -f build-ps1/pspsps.elf ]; then
    require_file build-ps1/pspsps.elf
fi

if [ -f build-ps1/pspsps.map ]; then
    require_file build-ps1/pspsps.map
fi

echo "artifact validation ok"
ls -lh build-ps1/pspsps.exe pspsps.bin pspsps.cue

