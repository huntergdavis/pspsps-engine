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

reject_text() {
    local pattern="$1"
    local path="$2"
    if grep -q "$pattern" "$path"; then
        echo "unexpected '$pattern' in $path" >&2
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
require_file build-assets/COMMON.P2D
require_file build-assets/LEVEL001.P2D
require_file build-assets/p2d_bundles_manifest.json
require_file build-assets/ps1_resident_sfx_manifest.json
require_file assets/raw/audio/resident_sfx.json
require_file src/ps1/generated/p3_ps1_sprite_assets.c
require_file src/ps1/generated/p3_ps1_sprite_assets.h
require_file src/ps1/generated/p3_ps1_audio_bank.c
require_file src/ps1/generated/p3_ps1_audio_bank.h
require_file tests/goldens/ps1_sprite_assets_manifest.json
require_file tests/goldens/p2d_bundles_manifest.json
require_file tests/goldens/ps1_resident_sfx_manifest.json

require_text "PSPSPS.EXE" config/ps1/SYSTEM.CNF
require_text "PSPSPS.EXE" config/ps1/cd_layout.xml
require_text "COMMON.P2D" config/ps1/cd_layout.xml
require_text "LEVEL001.P2D" config/ps1/cd_layout.xml
require_text "pspsps-ps1-sprite-assets-v1" tests/goldens/ps1_sprite_assets_manifest.json
require_text "pspsps-p2d-bundles-v1" tests/goldens/p2d_bundles_manifest.json
require_text "pspsps-ps1-resident-sfx-v1" tests/goldens/ps1_resident_sfx_manifest.json
require_text "P3_SHELL_RUN_COMPLETE" src/core/p3_shell.h
require_text "run_complete" src/core/p3_shell.c
require_text "RUN COMPLETE" src/core/p3_shell.c
require_text "SQUARE SAVE" src/core/p3_shell.c
require_text "completion_save_attempted" src/core/p3_shell.h
require_text "p3_storage_save(shell->storage, &shell->save)" src/core/p3_shell.c
require_text "TRIANGLE OPTIONS" src/core/p3_shell.c
require_text "options_return_state" src/core/p3_shell.h
require_text "go_options(shell, P3_SHELL_PAUSE)" src/core/p3_shell.c
require_text "pause_save_attempted" src/core/p3_shell.h
require_text "test_shell_pause_save_action_persists_without_resuming" tests/unit/test_main.c
require_text "test_shell_pause_save_action_failure_paths" tests/unit/test_main.c
require_text "test_shell_pause_save_prompt_clears_on_reentry" tests/unit/test_main.c
require_text "P3_SHELL_NAME_ENTRY" src/core/p3_shell.h
require_text "ENTER INITIALS" src/core/p3_shell.c
require_text "finish_name_entry" src/core/p3_shell.c
require_text "preview_completed_rank" src/core/p3_shell.c
require_text "test_shell_name_entry_controls_confirm_score" tests/unit/test_main.c
require_text "test_shell_name_entry_circle_skip_uses_default_initials" tests/unit/test_main.c
require_text "P3_SAVE_MENU_RETRY" src/core/p3_shell.h
require_text "> RETRY" src/core/p3_shell.c
require_text "save_retry_menu_item" src/core/p3_shell.h
require_text "perform_save_load_action" src/core/p3_shell.c
require_text "test_shell_save_load_retry_load_action" tests/unit/test_main.c
require_text "test_shell_save_load_retry_save_action" tests/unit/test_main.c
require_text "P3_OPTIONS_MENU_DIFFICULTY" src/core/p3_shell.h
require_text "DIFF HARD" src/core/p3_shell.c
require_text "cycle_difficulty" src/core/p3_shell.c
require_text "p3_game_set_difficulty" src/core/p3_game.h
require_text "respawn_score_penalty" src/core/p3_game.c
require_text "test_shell_difficulty_applies_to_gameplay_hash" tests/unit/test_main.c
require_text "test_game_difficulty_respawn_score_penalty" tests/unit/test_main.c
require_text "test_game_difficulty_does_not_change_jump_velocity" tests/unit/test_main.c
require_text "shell_can_idle_to_attract" src/core/p3_shell.c
require_text "options_return_state != P3_SHELL_PAUSE" src/core/p3_shell.c
require_text "test_shell_submenus_idle_to_attract" tests/unit/test_main.c
require_text "P3_CONTROL_SCHEME_SQUARE_JUMP" src/core/p3_save.h
require_text "control_scheme" src/core/p3_save.c
require_text "P3_OPTIONS_MENU_CONTROLS" src/core/p3_shell.h
require_text "JUMP SQUARE" src/core/p3_shell.c
require_text "gameplay_input_for_settings" src/core/p3_shell.c
require_text "test_shell_control_scheme_maps_gameplay_jump" tests/unit/test_main.c
require_text "reduced_camera_motion" src/core/p3_save.c
require_text "P3Progress" src/core/p3_save.h
require_text "P3_SAVE_PAYLOAD_LEGACY_FIXED_BYTES" src/core/p3_save.c
require_text "completed_level_mask" src/core/p3_save.c
require_text "test_save_legacy_payload_defaults_progress" tests/unit/test_main.c
require_text "test_shell_progress_updates_on_start_and_completion" tests/unit/test_main.c
require_text "test_shell_progress_persists_through_explicit_save_load" tests/unit/test_main.c
require_text "P3_MENU_CONTINUE_GAME" src/core/p3_shell.h
require_text "progress_display_level" src/core/p3_shell.c
require_text "push_progress_summary" src/core/p3_shell.c
require_text "CONTINUE L%02u" src/core/p3_shell.c
require_text "test_shell_continue_starts_primary_progress_without_storage_io" tests/unit/test_main.c
require_text "test_shell_progress_rows_render_primary_slot" tests/unit/test_main.c
require_file tests/replays/no_level_jump.replay
require_file tests/goldens/no_level_jump.golden
require_text "p3_replay_tests" CMakeLists.txt
require_text "tests/replay/test_replay_main.c" CMakeLists.txt
require_text "replay_state_hash" tests/replay/test_replay_main.c
require_text "final_render_hash" tests/goldens/no_level_jump.golden
require_text "P3_OPTIONS_MENU_CAMERA" src/core/p3_shell.h
require_text "CAM LOCK" src/core/p3_shell.c
require_text "p3_game_set_reduced_camera_motion" src/core/p3_game.h
require_text "test_game_reduced_camera_motion_locks_loaded_camera" tests/unit/test_main.c
require_text "test_shell_camera_motion_applies_to_current_game" tests/unit/test_main.c

if [ -f build-ps1/pspsps.elf ]; then
    require_file build-ps1/pspsps.elf
fi

if [ -f build-ps1/pspsps.map ]; then
    require_file build-ps1/pspsps.map
    require_text "p3_ps1_renderer_render" build-ps1/pspsps.map
    require_text "p3_ps1_input_read" build-ps1/pspsps.map
    require_text "p3_shell_step" build-ps1/pspsps.map
    require_text "p3_shell_set_debug_stats" build-ps1/pspsps.map
    require_text "p3_game_step" build-ps1/pspsps.map
    require_text "p3_game_set_reduced_camera_motion" build-ps1/pspsps.map
    require_text "p3_level_parse_chunks" build-ps1/pspsps.map
    require_text "p3_level_tile_is_solid" build-ps1/pspsps.map
    require_text "p3_shell_set_level" build-ps1/pspsps.map
    require_text "p3_ps1_assets_upload" build-ps1/pspsps.map
    require_text "p3_ps1_assets_load_from_cd" build-ps1/pspsps.map
    require_text "p3_p2d_parse_header" build-ps1/pspsps.map
    require_text "p3_ps1_cd_probe_bundles" build-ps1/pspsps.map
    require_text "p3_ps1_cd_probe_init" build-ps1/pspsps.map
    require_text "p3_ps1_cd_read_common_chunk" build-ps1/pspsps.map
    require_text "p3_ps1_cd_read_level001_chunk" build-ps1/pspsps.map
    require_text "p3_ps1_level_load_from_cd" build-ps1/pspsps.map
    require_text "p3_ps1_storage_as_storage" build-ps1/pspsps.map
    require_text "p3_ps1_storage_init" build-ps1/pspsps.map
    require_text "p3_ps1_spi_create_request" build-ps1/pspsps.map
    require_text "p3_ps1_spi_set_poll_rate" build-ps1/pspsps.map
    require_text "p3_shell_build_audio_list" build-ps1/pspsps.map
    require_text "p3_audio_sfx_slot_for_id" build-ps1/pspsps.map
    require_text "p3_ps1_audio_init" build-ps1/pspsps.map
    require_text "p3_ps1_audio_upload" build-ps1/pspsps.map
    require_text "p3_ps1_audio_play_list" build-ps1/pspsps.map
    require_text "p3_ps1_audio_play_slot" build-ps1/pspsps.map
    require_text "p3_ps1_audio_resident_bank" build-ps1/pspsps.map
    require_text "p3_ps1_audio_sample_ui_move" build-ps1/pspsps.map
    reject_text "p3_ps1_audio_stream" build-ps1/pspsps.map
    reject_text "p3_ps1_audio_load_from_cd" build-ps1/pspsps.map
    reject_text "p3_ps1_sprite_atlas_words" build-ps1/pspsps.map
    reject_text "p3_ps1_sprite_clut_words" build-ps1/pspsps.map
fi

python3 - <<'PY'
import json
import re
from pathlib import Path

header = Path("src/ps1/p3_ps1_audio.h").read_text(encoding="utf-8")
bank_header = Path("src/ps1/generated/p3_ps1_audio_bank.h").read_text(encoding="utf-8")
manifest = json.loads(Path("build-assets/ps1_resident_sfx_manifest.json").read_text(encoding="utf-8"))
golden = json.loads(Path("tests/goldens/ps1_resident_sfx_manifest.json").read_text(encoding="utf-8"))

def define_int(name: str, text: str) -> int:
    match = re.search(rf"^#define\s+{name}\s+(0x[0-9A-Fa-f]+|\d+)u?$", text, re.MULTILINE)
    if not match:
        raise SystemExit(f"missing numeric audio define: {name}")
    return int(match.group(1), 0)

if manifest != golden:
    raise SystemExit("resident SFX manifest differs from golden")

spu_start = define_int("P3_PS1_AUDIO_SPU_DATA_START", header)
voice_count = define_int("P3_PS1_AUDIO_VOICE_COUNT", header)
slot_count = define_int("P3_PS1_AUDIO_BANK_SLOT_COUNT", bank_header)
sample_bytes = define_int("P3_PS1_AUDIO_BANK_SAMPLE_BYTES", bank_header)
bank_bytes = define_int("P3_PS1_AUDIO_BANK_BYTES", bank_header)

if spu_start < 0x1010:
    raise SystemExit(f"audio SPU start overlaps reserved region: 0x{spu_start:x}")
if voice_count > 8:
    raise SystemExit(f"resident audio voice pool too large: {voice_count}")
if slot_count != 8 or manifest["stats"]["slots"] != slot_count:
    raise SystemExit(f"resident audio slot mismatch: {slot_count}")
if sample_bytes % 64 != 0 or bank_bytes % 64 != 0:
    raise SystemExit("resident audio samples must stay 64-byte DMA aligned")
if bank_bytes != sample_bytes * slot_count:
    raise SystemExit(f"resident audio bank mismatch: {bank_bytes} != {sample_bytes} * {slot_count}")
if manifest["sample_bytes"] != sample_bytes or manifest["stats"]["bank_bytes"] != bank_bytes:
    raise SystemExit("resident audio manifest/header byte mismatch")
for index, sample in enumerate(manifest["samples"]):
    if sample["slot"] != index or sample["byte_count"] != sample_bytes:
        raise SystemExit(f"resident audio sample mismatch at slot {index}")
if bank_bytes > manifest["budgets"]["max_bank_bytes"] or bank_bytes > 96 * 1024:
    raise SystemExit(f"resident audio bank over phase-1 UI/player budget: {bank_bytes}")

source = Path("src/ps1/p3_ps1_audio.c").read_text(encoding="utf-8")
for forbidden in ("p3_ps1_cd_", "CdRead", "CdControl", "XA", "stream"):
    if forbidden in source:
        raise SystemExit(f"resident audio backend introduced forbidden streaming/CD token: {forbidden}")
for forbidden in ("P3_PS1_AUDIO_BLOCK", "sample_click_high", "sample_click_low", "sample_pop", "sample_thud"):
    if forbidden in source:
        raise SystemExit(f"resident audio backend still owns placeholder sample data: {forbidden}")

print(
    "ps1 resident audio: "
    f"spu_start=0x{spu_start:x} voices={voice_count} "
    f"sample={sample_bytes}B bank={bank_bytes}B"
)
PY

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

python3 - <<'PY'
import binascii
import json
import struct
from pathlib import Path

alignment = 2048
manifest = json.loads(Path("build-assets/p2d_bundles_manifest.json").read_text(encoding="utf-8"))
golden = json.loads(Path("tests/goldens/p2d_bundles_manifest.json").read_text(encoding="utf-8"))
if manifest != golden:
    raise SystemExit("P2D bundle manifest differs from golden")

def parse(path: Path):
    data = path.read_bytes()
    header = struct.unpack_from("<4sHHIIIIII", data, 0)
    magic, version, kind, chunk_count, header_size, toc_size, file_size, file_alignment, _ = header
    if magic != b"P2D\0" or version != 1 or header_size != 32:
        raise SystemExit(f"{path.name}: invalid P2D header")
    if file_alignment != alignment or file_size != len(data) or file_size % alignment != 0:
        raise SystemExit(f"{path.name}: invalid size/alignment")
    if toc_size != header_size + chunk_count * 32:
        raise SystemExit(f"{path.name}: invalid chunk table size")

    chunks = []
    for index in range(chunk_count):
        offset = header_size + index * 32
        raw = struct.unpack_from("<4s4sIIIIHHI", data, offset)
        ctype, memory, chunk_offset, compressed, uncompressed, crc32, flags, chunk_alignment, _ = raw
        if chunk_offset % alignment != 0 or chunk_alignment != alignment:
            raise SystemExit(f"{path.name}: unaligned chunk {ctype!r}")
        if flags != 0 or compressed != uncompressed:
            raise SystemExit(f"{path.name}: unsupported compressed chunk {ctype!r}")
        payload = data[chunk_offset:chunk_offset + compressed]
        if len(payload) != compressed or (binascii.crc32(payload) & 0xFFFFFFFF) != crc32:
            raise SystemExit(f"{path.name}: bad chunk crc {ctype!r}")
        chunks.append(
            {
                "type": ctype.decode("ascii"),
                "memory": memory.decode("ascii").strip(),
                "offset": chunk_offset,
                "size": compressed,
                "crc32": crc32,
            }
        )
    return {"kind": kind, "chunk_count": chunk_count, "chunks": chunks, "size_bytes": file_size}

common = parse(Path("build-assets/COMMON.P2D"))
level = parse(Path("build-assets/LEVEL001.P2D"))
if common["kind"] != 1 or level["kind"] != 2:
    raise SystemExit("P2D bundle kind mismatch")
if common["chunks"] != manifest["bundles"][0]["chunks"]:
    raise SystemExit("COMMON.P2D chunk table differs from manifest")
if level["chunks"] != manifest["bundles"][1]["chunks"]:
    raise SystemExit("LEVEL001.P2D chunk table differs from manifest")
if common["size_bytes"] > manifest["budgets"]["max_common_bytes"]:
    raise SystemExit("COMMON.P2D exceeds byte budget")
if level["size_bytes"] > manifest["budgets"]["max_level_bytes"]:
    raise SystemExit("LEVEL001.P2D exceeds byte budget")
if manifest["stats"]["sprite_vram_bytes"] > manifest["budgets"]["max_sprite_vram_bytes"]:
    raise SystemExit("P2D sprite VRAM budget exceeded")
if manifest["stats"]["level_tile_spans"] > manifest["budgets"]["max_level_tile_spans"]:
    raise SystemExit("P2D level tile span budget exceeded")
if manifest["stats"]["level_entities"] > manifest["budgets"]["max_level_entities"]:
    raise SystemExit("P2D level entity budget exceeded")
print(
    "p2d bundles: "
    f"common={common['size_bytes']}B/{common['chunk_count']} chunks "
    f"level={level['size_bytes']}B/{level['chunk_count']} chunks"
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
