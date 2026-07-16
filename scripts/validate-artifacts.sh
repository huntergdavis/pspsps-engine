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

require_same() {
    local expected="$1"
    local actual="$2"
    if ! cmp -s "$expected" "$actual"; then
        echo "disc artifact differs from build output: $actual" >&2
        exit 1
    fi
}

validate_rooftop_manifest() {
    local path="$1"

    python3 - "$path" <<'PY'
import json
import sys

path = sys.argv[1]


def fail(message):
    raise SystemExit(f"invalid rooftop manifest {path}: {message}")


try:
    with open(path, "r", encoding="utf-8") as handle:
        manifest = json.load(handle)
except (OSError, json.JSONDecodeError) as error:
    fail(str(error))

expected_fields = {
    ("schema",): "zoomies-ps1-rooftop-atlas-v1",
    ("atlas", "width"): 64,
    ("atlas", "height"): 128,
    ("atlas", "bytes"): 4096,
    ("atlas", "vram_words", "x"): 608,
    ("atlas", "vram_words", "y"): 0,
    ("atlas", "vram_words", "width"): 16,
    ("atlas", "vram_words", "height"): 128,
    ("atlas", "texture_page_words", "x"): 576,
    ("atlas", "texture_page_words", "y"): 0,
    ("atlas", "clut_words", "x"): 320,
    ("atlas", "clut_words", "y"): 256,
    ("atlas", "clut_words", "width"): 16,
    ("atlas", "clut_words", "height"): 4,
}

for keys, expected in expected_fields.items():
    value = manifest
    try:
        for key in keys:
            value = value[key]
    except (KeyError, TypeError):
        fail(f"missing {'.'.join(keys)}")
    if value != expected:
        fail(f"{'.'.join(keys)} is {value!r}, expected {expected!r}")

eras = manifest.get("eras")
if not isinstance(eras, list) or len(eras) != 4:
    fail("eras must contain exactly four entries")

expected_names = ["1950s", "1980s", "2000s", "modern"]
color_caps = [4, 12, 15, 15]
names = [era.get("name") if isinstance(era, dict) else None for era in eras]
if names != expected_names:
    fail(f"era names are {names!r}, expected {expected_names!r}")

for era, cap in zip(eras, color_caps):
    colors = era.get("colors")
    if not isinstance(colors, int) or isinstance(colors, bool):
        fail(f"{era['name']}.colors must be an integer")
    if colors < 1 or colors > cap:
        fail(f"{era['name']}.colors is {colors}, expected 1..{cap}")
PY
}

require_file build-ps1/pspsps.exe
require_file Zoomies.bin
require_file Zoomies.cue
require_file assets/branding/Zoomies-cover.png
require_file scripts/install-duckstation-cover.sh
require_file build-assets/COMMON.P2D
require_file build-assets/LEVEL001.P2D
require_file build-assets/music/xa/ZOOMIES.XA
require_file build-assets/music/xa/MANIFEST.tsv
require_file build-assets/music/masters/MASTERING.tsv
require_file build-assets/music/masters/TOOLCHAIN.txt
require_file build-assets/music/masters/gfx_level_1_1950s__malt_shop_bop.wav
require_file build-assets/music/masters/gfx_level_2_1980s__cyber_runner.wav
require_file build-assets/music/masters/gfx_level_3_2000s__shiny_tech.wav
require_file build-assets/music/masters/gfx_level_4_modern__jump_slide_race.wav
require_file build-assets/p2d_bundles_manifest.json
require_file build-assets/ps1_resident_sfx_manifest.json
require_file assets/raw/audio/resident_sfx.json
require_file assets/raw/audio/sfx/MASTERING.tsv
require_file config/ps1/zoomies_sfx_sources.sha256
require_file config/ps1/zoomies_sfx_masters.sha256
require_file docs/SOUND_EFFECTS_CREDITS.md
require_file research/audio/sfx/SOURCES.tsv
require_file research/audio/sfx/ATTRIBUTION.md
require_file scripts/prepare-zoomies-sfx.sh
require_file src/ps1/generated/p3_ps1_sprite_assets.c
require_file src/ps1/generated/p3_ps1_sprite_assets.h
require_file src/ps1/generated/p3_ps1_audio_bank.c
require_file src/ps1/generated/p3_ps1_audio_bank.h
require_file src/ps1/generated/p3_ps1_effect_assets.h
require_file src/ps1/generated/p3_ps1_gameplay_items.h
require_text "aligned(4)" src/ps1/generated/p3_ps1_gameplay_items.h
require_file src/ps1/generated/p3_ps1_rooftop_assets.h
require_text "P3_PS1_ROOFTOP_ATLAS_WORD_COUNT" src/ps1/generated/p3_ps1_rooftop_assets.h
require_text "aligned(4)" src/ps1/generated/p3_ps1_rooftop_assets.h
require_file assets/raw/rooftops/reviewed/review_manifest.json
require_file build-assets/rooftops/packed_manifest.json
require_file build-assets/rooftops/tiles.png
require_file build-assets/rooftops/seams.png
require_file build-assets/rooftops/collision.png
require_file build-assets/rooftops/seam_heatmap.png
validate_rooftop_manifest build-assets/rooftops/packed_manifest.json
require_file assets/raw/effects/oops_1950s.png
require_file assets/raw/effects/oops_1980s.png
require_file assets/raw/effects/oops_2000s.png
require_file assets/raw/effects/oops_modern.png
require_file assets/raw/effects/good_boy_1950s.png
require_file assets/raw/effects/good_boy_1980s.png
require_file assets/raw/effects/good_boy_2000s.png
require_file assets/raw/effects/good_boy_modern.png
require_file assets/raw/effects/cleaned/oops_1950s.png
require_file assets/raw/effects/cleaned/oops_1980s.png
require_file assets/raw/effects/cleaned/oops_2000s.png
require_file assets/raw/effects/cleaned/oops_modern.png
require_file assets/raw/effects/cleaned/good_boy_1950s.png
require_file assets/raw/effects/cleaned/good_boy_1980s.png
require_file assets/raw/effects/cleaned/good_boy_2000s.png
require_file assets/raw/effects/cleaned/good_boy_modern.png
require_file assets/raw/gameplay-items/masters/treat_1950s.png
require_file assets/raw/gameplay-items/masters/treat_1980s.png
require_file assets/raw/gameplay-items/masters/treat_2000s.png
require_file assets/raw/gameplay-items/masters/treat_modern.png
require_file assets/raw/gameplay-items/masters/hazard_1950s.png
require_file assets/raw/gameplay-items/masters/hazard_1980s.png
require_file assets/raw/gameplay-items/masters/hazard_2000s.png
require_file assets/raw/gameplay-items/masters/hazard_modern.png
require_file assets/raw/gameplay-items/cleaned/treat_1950s.png
require_file assets/raw/gameplay-items/cleaned/treat_1980s.png
require_file assets/raw/gameplay-items/cleaned/treat_2000s.png
require_file assets/raw/gameplay-items/cleaned/treat_modern.png
require_file assets/raw/gameplay-items/cleaned/hazard_1950s.png
require_file assets/raw/gameplay-items/cleaned/hazard_1980s.png
require_file assets/raw/gameplay-items/cleaned/hazard_2000s.png
require_file assets/raw/gameplay-items/cleaned/hazard_modern.png
require_file tests/goldens/ps1_sprite_assets_manifest.json
require_file tests/goldens/p2d_bundles_manifest.json
require_file tests/goldens/ps1_resident_sfx_manifest.json
require_file VERSION
require_file config/ps1/zoomies_xa_sources.sha256
require_file config/ps1/zoomies_soundtrack_sources.sha256
require_file config/ps1/zoomies_audio_toolchain.txt
require_file config/ps1/zoomies_xa_expected.sha256
require_file config/ps1/zoomies_xa_disc_expected.sha256
require_file config/ps1/scamper_asset_sources.sha256

require_text 'BOOT = cdrom:\\ZOOM_000[.]01;1' config/ps1/SYSTEM.CNF
require_text 'image_name="Zoomies[.]bin" cue_sheet="Zoomies[.]cue"' config/ps1/cd_layout.xml
require_text 'application="ZOOMIES"' config/ps1/cd_layout.xml
require_text 'volume="ZOOMIES"' config/ps1/cd_layout.xml
require_text 'publisher="ZOOMIES"' config/ps1/cd_layout.xml
require_text 'name="ZOOM_000[.]01"' config/ps1/cd_layout.xml
require_text "COMMON.P2D" config/ps1/cd_layout.xml
require_text "LEVEL001.P2D" config/ps1/cd_layout.xml
require_text 'name="COVER[.]PNG"' config/ps1/cd_layout.xml
require_text "ZOOMIES.XA" config/ps1/cd_layout.xml
require_text 'FILE "Zoomies[.]bin" BINARY' Zoomies.cue
require_text "TRACK 01 MODE2/2352" Zoomies.cue
reject_text "TRACK 02 AUDIO" Zoomies.cue
require_text '#define P3_MC_FILENAME "BAZOOM-00001ZOOMIES"' src/ps1/p3_ps1_storage.c
require_text '#define P3_MC_LEGACY_FILENAME "BASLUS-00000PSP3"' src/ps1/p3_ps1_storage.c
require_text 'loaded legacy; save to migrate' src/ps1/p3_ps1_storage.c
python3 - <<'PY'
from pathlib import Path
import re
import xml.etree.ElementTree as ET

system_cnf = Path("config/ps1/SYSTEM.CNF").read_text(encoding="ascii")
boot = re.search(r"^BOOT\s*=\s*cdrom:\\([^;]+);1\s*$", system_cnf, re.MULTILINE)
if boot is None:
    raise SystemExit("SYSTEM.CNF has no parseable PS1 boot executable")
boot_name = boot.group(1)
serial = boot_name.replace(".", "").replace("_", "-").upper()
if boot_name != "ZOOM_000.01" or serial != "ZOOM-00001":
    raise SystemExit(f"unexpected boot identity: executable={boot_name!r} serial={serial!r}")

root = ET.parse("config/ps1/cd_layout.xml").getroot()
if root.attrib != {"image_name": "Zoomies.bin", "cue_sheet": "Zoomies.cue"}:
    raise SystemExit(f"unexpected CD artifact names: {root.attrib!r}")
identifiers = root.find("./track/identifiers")
if identifiers is None:
    raise SystemExit("cd_layout.xml has no identifiers")
for field in ("application", "volume", "publisher"):
    if identifiers.attrib.get(field) != "ZOOMIES":
        raise SystemExit(f"ISO {field} is not ZOOMIES")
disc_files = {node.attrib.get("name"): node.attrib.get("source") for node in root.findall("./track/directory_tree/file")}
if disc_files.get(boot_name) != "../../build-ps1/pspsps.exe":
    raise SystemExit(f"boot executable is not packed from the PS1 build: {disc_files!r}")
if disc_files.get("COVER.PNG") != "../../assets/branding/Zoomies-cover.png":
    raise SystemExit(f"cover art is not packed from the branding asset: {disc_files!r}")

cover = Path("assets/branding/Zoomies-cover.png").read_bytes()
if cover[:8] != b"\x89PNG\r\n\x1a\n" or len(cover) < 24:
    raise SystemExit("Zoomies cover is not a valid PNG container")
width = int.from_bytes(cover[16:20], "big")
height = int.from_bytes(cover[20:24], "big")
if width < 640 or height < 320:
    raise SystemExit(f"Zoomies cover is not high-resolution: {width}x{height}")

storage_source = Path("src/ps1/p3_ps1_storage.c").read_text(encoding="ascii")
filenames = dict(re.findall(r'^#define (P3_MC_(?:LEGACY_)?FILENAME) "([^"]+)"$', storage_source, re.MULTILINE))
expected = {
    "P3_MC_FILENAME": "BAZOOM-00001ZOOMIES",
    "P3_MC_LEGACY_FILENAME": "BASLUS-00000PSP3",
}
if filenames != expected:
    raise SystemExit(f"unexpected memory-card identities: {filenames!r}")
if any(len(value) > 20 for value in filenames.values()):
    raise SystemExit(f"memory-card filename exceeds the PS1 20-byte limit: {filenames!r}")
print(f"disc identity: executable={boot_name} serial={serial} title=ZOOMIES")
PY
require_text 'P3_EMBEDDED_PAD_SCRIPT.*= "";' src/ps1/p3_padscript_embedded.h
require_text "P3RS_TAKEOVER_DURATION 45u" src/core/p3_runner_shell.h
require_text "p3_ps1_audio_play_list(&audio, &shell.audio)" src/ps1/main.c
python3 - <<'PY'
from pathlib import Path

source = Path("src/ps1/main.c").read_text(encoding="ascii")
ordered_calls = (
    "p3_ps1_audio_play_list(&audio, &shell.audio)",
    "p3_ps1_music_set_takeover_duck(",
    "p3_ps1_music_update_for_fidelity(",
)
positions = [source.index(call) for call in ordered_calls]
if positions != sorted(positions) or len(set(positions)) != len(positions):
    raise SystemExit("PS1 event SFX must key on before XA duck/filter updates")
PY
require_text "P3_AUDIO_SFX_OOPS_1950S" src/core/p3_runner_shell.c
require_text "P3_AUDIO_SFX_GOOD_BOY_MODERN" src/core/p3_runner_shell.c
require_text "upload_resident_presentation_assets" src/ps1/p3_ps1_renderer.c
require_text "draw_gameplay_item" src/ps1/p3_ps1_renderer.c
require_text "draw_building_column" src/ps1/p3_ps1_renderer.c
require_text "static void test_building_column_render_commands(void)" tests/runner/test_runner_main.c
require_text "test_building_column_render_commands();" tests/runner/test_runner_main.c
reject_text "static void draw_prickle" src/ps1/p3_ps1_renderer.c
reject_text "static void draw_steak" src/ps1/p3_ps1_renderer.c
reject_text "upload_bezel_tier" src/ps1/p3_ps1_renderer.c
require_text "pspsps-ps1-sprite-assets-v1" tests/goldens/ps1_sprite_assets_manifest.json
require_text "pspsps-p2d-bundles-v1" tests/goldens/p2d_bundles_manifest.json
require_text "zoomies-ps1-resident-sfx-v2" tests/goldens/ps1_resident_sfx_manifest.json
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

python3 - <<'PY'
from pathlib import Path
import re

version = Path("VERSION").read_text(encoding="utf-8").strip()
if not re.fullmatch(r"(?:0|[1-9][0-9]*)\.(?:0|[1-9][0-9]*)\.(?:0|[1-9][0-9]*)", version):
    raise SystemExit(f"invalid project VERSION: {version!r}")
major, minor, patch = version.split(".")
header = Path("src/core/p3_version.h").read_text(encoding="utf-8")
expected = {
    "P3_VERSION_MAJOR": major,
    "P3_VERSION_MINOR": minor,
    "P3_VERSION_PATCH": patch,
    "P3_VERSION_STRING": f'"{version}"',
}
for name, value in expected.items():
    match = re.search(rf"^#define {name} (.+)$", header, re.MULTILINE)
    if match is None or match.group(1) != value:
        raise SystemExit(f"{name} does not match VERSION={version}")
exe = Path("build-ps1/pspsps.exe").read_bytes()
if version.encode("ascii") not in exe:
    raise SystemExit(f"PS1 executable does not contain VERSION={version}")
print(f"project version: {version}")
PY

./scripts/validate-zoomies-xa.py

read -r expected_xa_sha256 expected_xa_name < config/ps1/zoomies_xa_expected.sha256
actual_xa_sha256="$(sha256sum build-assets/music/xa/ZOOMIES.XA | awk '{print $1}')"
if [[ "$expected_xa_name" != "ZOOMIES.XA" || "$expected_xa_sha256" != "$actual_xa_sha256" ]]; then
    echo "interleaved Zoomies XA differs from approved hash: $actual_xa_sha256" >&2
    exit 1
fi

if [ -f build-ps1/pspsps.elf ]; then
    require_file build-ps1/pspsps.elf
fi

if [ -f build-ps1/pspsps.map ]; then
    require_file build-ps1/pspsps.map
    require_text "p3_ps1_renderer_render" build-ps1/pspsps.map
    require_text "p3_ps1_input_read" build-ps1/pspsps.map
    require_text "p3_runner_shell_init" build-ps1/pspsps.map
    require_text "p3_runner_shell_step" build-ps1/pspsps.map
    require_text "p3_runner_shell_build_render_list" build-ps1/pspsps.map
    require_text "p3_runner_init" build-ps1/pspsps.map
    require_text "p3_runner_init_level1" build-ps1/pspsps.map
    require_text "p3_runner_step" build-ps1/pspsps.map
    require_text "p3_runner_build_render_list" build-ps1/pspsps.map
    require_text "p3_render_push_text" build-ps1/pspsps.map
    require_text "p3_ps1_cd_init" build-ps1/pspsps.map
    require_text "p3_ps1_music_init" build-ps1/pspsps.map
    require_text "p3_ps1_music_update_for_fidelity" build-ps1/pspsps.map
    require_text "p3_ps1_music_fidelity_for_shell_state" build-ps1/pspsps.map
    require_text "checked_command" build-ps1/pspsps.map
    require_text "music_ready_callback" build-ps1/pspsps.map
    require_text "music_autopause_callback" build-ps1/pspsps.map
    require_text "p3_ps1_music_restart_latches" build-ps1/pspsps.map
    require_text "p3_audio_sfx_id_for_slot" build-ps1/pspsps.map
    require_text "p3_ps1_audio_init" build-ps1/pspsps.map
    require_text "p3_ps1_audio_upload" build-ps1/pspsps.map
    require_text "p3_ps1_audio_play_list" build-ps1/pspsps.map
    require_text "p3_ps1_audio_play_slot" build-ps1/pspsps.map
    require_text "p3_ps1_audio_resident_bank" build-ps1/pspsps.map
    require_text "p3_ps1_audio_sample_ui_move" build-ps1/pspsps.map
    for event in \
        oops_1950s oops_1980s oops_2000s oops_modern \
        good_boy_1950s good_boy_1980s good_boy_2000s good_boy_modern; do
        require_text "p3_ps1_audio_sample_${event}" build-ps1/pspsps.map
    done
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
bank_bytes = define_int("P3_PS1_AUDIO_BANK_BYTES", bank_header)
max_bank_bytes = define_int("P3_PS1_AUDIO_BANK_MAX_BYTES", bank_header)

if spu_start < 0x1010:
    raise SystemExit(f"audio SPU start overlaps reserved region: 0x{spu_start:x}")
if voice_count > 8:
    raise SystemExit(f"resident audio voice pool too large: {voice_count}")
if slot_count != 16 or manifest["stats"]["slots"] != slot_count:
    raise SystemExit(f"resident audio slot mismatch: {slot_count}")
if bank_bytes <= 0 or bank_bytes % 64 != 0:
    raise SystemExit("resident audio bank must stay non-empty and 64-byte DMA aligned")
if manifest["stats"]["bank_bytes"] != bank_bytes:
    raise SystemExit("resident audio manifest/header byte mismatch")
manifest_bytes = 0
for index, sample in enumerate(manifest["samples"]):
    if sample["slot"] != index or sample["byte_count"] <= 0 or sample["byte_count"] % 64 != 0:
        raise SystemExit(f"resident audio sample mismatch at slot {index}")
    manifest_bytes += sample["byte_count"]
if manifest_bytes != bank_bytes:
    raise SystemExit(f"resident audio sample bytes do not sum to bank: {manifest_bytes} != {bank_bytes}")
if bank_bytes > manifest["budgets"]["max_bank_bytes"] or bank_bytes > max_bank_bytes or max_bank_bytes > 64 * 1024:
    raise SystemExit(f"resident audio bank over 64 KiB budget: {bank_bytes}")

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
    f"slots={slot_count} bank={bank_bytes}B"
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

# Extract the just-built disc and prove mkpsxiso packed the exact executable and
# P2D bundles plus the approved XA image (mkpsxiso normalizes terminal sectors).
# shellcheck source=./docker-common.sh
source scripts/docker-common.sh
docker_init
image="${PSPSPS_PS1_IMAGE:-pspsps-engine-ps1-dev:amd64}"
disc_verify_dir="$(mktemp -d "${TMPDIR:-/tmp}/pspsps-disc-verify.XXXXXX")"
cleanup_disc_verify() {
    rm -rf "$disc_verify_dir"
}
trap cleanup_disc_verify EXIT
"${DOCKER_CMD[@]}" run --rm --platform linux/amd64 \
    --user "$(id -u):$(id -g)" \
    -v "$PWD":/project \
    -v "$disc_verify_dir":/verify \
    --entrypoint dumpsxiso \
    "$image" \
    -x /verify /project/Zoomies.bin >/dev/null
require_same build-ps1/pspsps.exe "$disc_verify_dir/ZOOM_000.01"
require_same build-assets/COMMON.P2D "$disc_verify_dir/COMMON.P2D"
require_same build-assets/LEVEL001.P2D "$disc_verify_dir/LEVEL001.P2D"
require_same assets/branding/Zoomies-cover.png "$disc_verify_dir/COVER.PNG"
python3 - build-assets/music/xa/ZOOMIES.XA "$disc_verify_dir/ZOOMIES.XA" <<'PY'
from pathlib import Path
import sys

sector_bytes = 2336
audio_sectors = 4 * 9600
sentinel_sectors = 4 * 20
form1_protected_offset = 2056

source = Path(sys.argv[1]).read_bytes()
disc = Path(sys.argv[2]).read_bytes()
expected_size = (audio_sectors + sentinel_sectors) * sector_bytes
if len(source) != expected_size or len(disc) != expected_size:
    raise SystemExit(
        f"disc XA size mismatch: source={len(source)} disc={len(disc)} expected={expected_size}"
    )
audio_bytes = audio_sectors * sector_bytes
if source[:audio_bytes] != disc[:audio_bytes]:
    raise SystemExit("disc XA audio sectors differ from the validated build output")
for sector in range(audio_sectors, audio_sectors + sentinel_sectors):
    start = sector * sector_bytes
    protected_end = start + form1_protected_offset
    if source[start:protected_end] != disc[start:protected_end]:
        raise SystemExit(f"disc XA sentinel content differs at sector {sector}")
print(
    "disc XA structure: 38400 audio sectors exact; "
    "80 sentinel sectors differ only in generated Form-1 protection bytes"
)
PY
disc_xa_sha256="$(sha256sum "$disc_verify_dir/ZOOMIES.XA" | awk '{print $1}')"
read -r expected_disc_xa_sha256 expected_disc_xa_name \
    < config/ps1/zoomies_xa_disc_expected.sha256
if [[ "$expected_disc_xa_name" != "ZOOMIES.XA" \
    || "$disc_xa_sha256" != "$expected_disc_xa_sha256" ]]; then
    echo "disc XA extraction differs from approved hash: $disc_xa_sha256" >&2
    exit 1
fi
rm -rf "$disc_verify_dir"
trap - EXIT
echo "disc contents: executable/P2D exact; XA extraction hash=$disc_xa_sha256"

if [ -f build-ps1/pspsps.elf ]; then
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
ls -lh build-ps1/pspsps.exe Zoomies.bin Zoomies.cue
