#!/usr/bin/env bash
# Build a temporary pad-script-enabled image and launch it directly into Practice.
# The source pad script and generated header are restored before DuckStation starts.
set -euo pipefail

cd "$(dirname "$0")/.."

pads="config/ps1/PADSCRIPT.TXT"
embedded="src/ps1/p3_padscript_embedded.h"
pads_backup="$(mktemp)"
embedded_backup="$(mktemp)"

restore_sources() {
    cp "$pads_backup" "$pads"
    cp "$embedded_backup" "$embedded"
    rm -f "$pads_backup" "$embedded_backup"
}
trap restore_sources EXIT INT TERM

cp "$pads" "$pads_backup"
cp "$embedded" "$embedded_backup"

python3 - "$pads" <<'PY'
from pathlib import Path
import sys

Path(sys.argv[1]).write_text(
    """# Enter Practice, then idle through the complete fidelity ladder.
wait 90
tap START
wait 20
tap DOWN
wait 15
tap CROSS
wait 60
""",
    encoding="utf-8",
)
PY

./scripts/build-assets.sh
PSPSPS_PADSCRIPT=1 ./scripts/build-ps1.sh
./scripts/make-cd-image.sh --assets-ready

# Keep the working tree's harness inputs unchanged; the built executable still
# contains the temporary script and the newly packed image will boot into Practice.
restore_sources
trap - EXIT INT TERM

exec ./scripts/run-duckstation.sh "$@"
