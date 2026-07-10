#!/usr/bin/env bash
# Open the generated Level 1 bezel in the reusable pixel-review web tool.
set -euo pipefail

cd "$(dirname "$0")/.."

python3 tools/gen_bezel.py

exec python3 tools/pixel_review/server.py \
    --image scratch/bezel-previews/bezel_FIFTIES.png \
    --mask assets/raw/sprites/tv_bezel_fifties.mask.json \
    --width 320 \
    --height 240 \
    --title "Level 1 / FIFTIES bezel" \
    --apply-command python3 tools/gen_bezel.py --write
