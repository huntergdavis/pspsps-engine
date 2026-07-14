#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/.."

scamper_root="${PSPSPS_SCAMPER_ROOT:-../scamper-engine}"
out_dir="${PSPSPS_ASSET_OUT_DIR:-build-assets}"
project_dir="$(pwd -P)"
out_dir="$(python3 - "$out_dir" <<'PY'
from pathlib import Path
import sys
print(Path(sys.argv[1]).resolve())
PY
)"

case "$out_dir" in
    "$project_dir"/build-*) ;;
    *)
        echo "unsafe asset output directory (must be project-local build-*): $out_dir" >&2
        exit 1
        ;;
esac

rm -rf "$out_dir"
mkdir -p "$out_dir"

python3 tools/gen_presentation_effects.py
python3 tools/gen_gameplay_items.py
python3 tools/gen_rooftop_tiles.py

python3 tools/assetc/assetc.py p2d-bundles \
    --scamper-root "$scamper_root" \
    --out-dir "$out_dir" \
    --manifest-out "$out_dir/p2d_bundles_manifest.json"

python3 tools/assetc/assetc.py resident-sfx-bank \
    --source assets/raw/audio/resident_sfx.json \
    --c-out src/ps1/generated/p3_ps1_audio_bank.c \
    --h-out src/ps1/generated/p3_ps1_audio_bank.h \
    --manifest-out "$out_dir/ps1_resident_sfx_manifest.json"

test -f "$out_dir/COMMON.P2D"
test -f "$out_dir/LEVEL001.P2D"
test -f "$out_dir/p2d_bundles_manifest.json"
test -f "$out_dir/ps1_resident_sfx_manifest.json"
test -f src/ps1/generated/p3_ps1_audio_bank.c
test -f src/ps1/generated/p3_ps1_audio_bank.h
ls -lh \
    "$out_dir/COMMON.P2D" \
    "$out_dir/LEVEL001.P2D" \
    "$out_dir/p2d_bundles_manifest.json" \
    "$out_dir/ps1_resident_sfx_manifest.json"
