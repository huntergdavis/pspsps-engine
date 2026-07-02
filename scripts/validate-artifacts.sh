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

require_max() {
    local label="$1"
    local value="$2"
    local max="$3"
    if [ "$value" -gt "$max" ]; then
        echo "$label over budget: $value > $max" >&2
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
    require_text "p3_ps1_renderer_render" build-ps1/pspsps.map
    require_text "p3_ps1_input_read" build-ps1/pspsps.map
    require_text "p3_shell_step" build-ps1/pspsps.map
    require_text "p3_game_step" build-ps1/pspsps.map
fi

if [ -f build-ps1/pspsps.elf ]; then
    # shellcheck source=./docker-common.sh
    source scripts/docker-common.sh
    docker_init
    image="${PSPSPS_PS1_IMAGE:-pspsps-engine-ps1-dev:amd64}"
    size_output="$("${DOCKER_CMD[@]}" run --rm --platform linux/amd64 \
        --user "$(id -u):$(id -g)" \
        -v "$PWD":/project \
        "$image" \
        mipsel-none-elf-size /project/build-ps1/pspsps.elf)"
    size_fields="$(printf '%s\n' "$size_output" | awk 'NR==2 { print $1, $2, $3, $4 }')"
    read -r text_size data_size bss_size total_size <<EOF
$size_fields
EOF
    require_max "PS1 text+data+bss" "$total_size" 524288
    echo "ps1 size: text=$text_size data=$data_size bss=$bss_size total=$total_size"
fi

echo "artifact validation ok"
ls -lh build-ps1/pspsps.exe pspsps.bin pspsps.cue
