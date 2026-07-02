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
require_file src/ps1/generated/p3_ps1_sprite_assets.c
require_file src/ps1/generated/p3_ps1_sprite_assets.h
require_file tests/goldens/ps1_sprite_assets_manifest.json

require_text "PSPSPS.EXE" config/ps1/SYSTEM.CNF
require_text "PSPSPS.EXE" config/ps1/cd_layout.xml
require_text "pspsps-ps1-sprite-assets-v1" tests/goldens/ps1_sprite_assets_manifest.json

if [ -f build-ps1/pspsps.elf ]; then
    require_file build-ps1/pspsps.elf
fi

if [ -f build-ps1/pspsps.map ]; then
    require_file build-ps1/pspsps.map
    require_text "p3_ps1_renderer_render" build-ps1/pspsps.map
    require_text "p3_ps1_input_read" build-ps1/pspsps.map
    require_text "p3_shell_step" build-ps1/pspsps.map
    require_text "p3_game_step" build-ps1/pspsps.map
    require_text "p3_ps1_assets_upload" build-ps1/pspsps.map
    require_text "p3_ps1_storage_as_storage" build-ps1/pspsps.map
    require_text "p3_ps1_storage_init" build-ps1/pspsps.map
    require_text "p3_ps1_spi_create_request" build-ps1/pspsps.map
    require_text "p3_ps1_spi_set_poll_rate" build-ps1/pspsps.map
    require_text "p3_ps1_sprite_atlas_words" build-ps1/pspsps.map
    require_text "p3_ps1_sprite_clut_words" build-ps1/pspsps.map
fi

python3 - <<'PY'
import json
from pathlib import Path

manifest = json.loads(Path("tests/goldens/ps1_sprite_assets_manifest.json").read_text(encoding="utf-8"))
stats = manifest["stats"]
budgets = manifest["budgets"]
if stats["vram_bytes"] > budgets["max_vram_bytes"]:
    raise SystemExit(f"sprite VRAM budget exceeded: {stats['vram_bytes']} > {budgets['max_vram_bytes']}")
if manifest["texture_vram"]["h"] > budgets["max_atlas_height"]:
    raise SystemExit("sprite atlas height budget exceeded")
if stats["frames"] > budgets["max_frames"]:
    raise SystemExit("sprite frame budget exceeded")
print(
    "ps1 sprite assets: "
    f"sprites={stats['sprites']} frames={stats['frames']} "
    f"atlas={stats['atlas_bytes']}B clut={stats['clut_bytes']}B "
    f"vram={stats['vram_bytes']}B"
)
PY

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
