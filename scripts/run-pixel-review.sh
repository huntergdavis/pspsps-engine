#!/usr/bin/env bash
# Open a generated bezel in the reusable pixel-review web tool.
set -euo pipefail

cd "$(dirname "$0")/.."

case "${1:-FIFTIES}" in
    1|FIFTIES|fifties)
        tier="FIFTIES"
        level="Level 1 / FIFTIES bezel"
        mask="assets/raw/sprites/tv_bezel_fifties.mask.json"
        ;;
    2|CRT|crt)
        tier="CRT"
        level="Level 2 / CRT bezel"
        mask="assets/raw/sprites/tv_bezel_crt.mask.json"
        ;;
    3|LCD|lcd)
        tier="LCD"
        level="Level 3 / LCD bezel"
        mask="assets/raw/sprites/tv_bezel_lcd.mask.json"
        ;;
    *)
        echo "Usage: $0 [1|FIFTIES|2|CRT|3|LCD]" >&2
        exit 2
        ;;
esac

python3 tools/gen_bezel.py

exec python3 tools/pixel_review/server.py \
    --image "scratch/bezel-previews/bezel_${tier}.png" \
    --mask "$mask" \
    --width 320 \
    --height 240 \
    --title "$level" \
    --apply-command python3 tools/gen_bezel.py --write
