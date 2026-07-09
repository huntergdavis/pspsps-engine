#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/.."

# shellcheck source=./docker-common.sh
source scripts/docker-common.sh
docker_init

image="${PSPSPS_PS1_IMAGE:-pspsps-engine-ps1-dev:amd64}"
build_dir="/project/build-ps1"
container_user="$(id -u):$(id -g)"

if [ "${1:-}" = "clean" ]; then
    rm -rf build-ps1
fi

# Embed config/ps1/PADSCRIPT.TXT into a C string header for the headless
# pad-script harness ONLY when PSPSPS_PADSCRIPT=1 (set by capture-tiers.sh).
# Normal/interactive builds always embed an empty script, so run-duckstation.sh
# can never accidentally boot a scripted auto-test run.
PSPSPS_PADSCRIPT="${PSPSPS_PADSCRIPT:-0}" python3 - <<'PY'
import os
from pathlib import Path
root = Path.cwd()
src = root / "config/ps1/PADSCRIPT.TXT"
out = root / "src/ps1/p3_padscript_embedded.h"
enabled = os.environ.get("PSPSPS_PADSCRIPT", "0") == "1"
text = src.read_text() if (enabled and src.is_file()) else ""
esc = text.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n")
out.write_text(
    "#ifndef P3_PADSCRIPT_EMBEDDED_H\n"
    "#define P3_PADSCRIPT_EMBEDDED_H\n\n"
    "/* Generated from config/ps1/PADSCRIPT.TXT by scripts/build-ps1.sh. */\n"
    f'static const char P3_EMBEDDED_PAD_SCRIPT[] = "{esc}";\n\n'
    "#endif\n"
)
print(f"embedded pad-script: {len(text)} chars -> {out}")
PY

"${DOCKER_CMD[@]}" run --rm --platform linux/amd64 \
    --user "$container_user" \
    -v "$PWD":/project \
    "$image" \
    bash -lc "
        set -euo pipefail
        cmake -G 'Unix Makefiles' \
            -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY \
            -DPSPSPS_BUILD_PS1=ON \
            -DPSPSPS_BUILD_TESTS=OFF \
            -S /project \
            -B $build_dir
        cmake --build $build_dir --target pspsps
    "

test -f build-ps1/pspsps.exe
ls -lh build-ps1/pspsps.exe
