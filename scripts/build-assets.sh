#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/.."

scamper_root="${PSPSPS_SCAMPER_ROOT:-../scamper-engine}"
out_dir="${PSPSPS_ASSET_OUT_DIR:-build-assets}"

rm -rf "$out_dir"
mkdir -p "$out_dir"

python3 tools/assetc/assetc.py p2d-bundles \
    --scamper-root "$scamper_root" \
    --out-dir "$out_dir" \
    --manifest-out "$out_dir/p2d_bundles_manifest.json"

test -f "$out_dir/COMMON.P2D"
test -f "$out_dir/LEVEL001.P2D"
test -f "$out_dir/p2d_bundles_manifest.json"
ls -lh "$out_dir/COMMON.P2D" "$out_dir/LEVEL001.P2D" "$out_dir/p2d_bundles_manifest.json"
