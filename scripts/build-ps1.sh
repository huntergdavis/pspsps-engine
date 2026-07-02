#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/.."

docker_cmd="${DOCKER:-docker}"
image="${PSPSPS_PS1_IMAGE:-pspsps-engine-ps1-dev:amd64}"
build_dir="/project/build-ps1"

if ! command -v "$docker_cmd" >/dev/null 2>&1; then
    echo "Docker command not found: $docker_cmd" >&2
    exit 127
fi

if [ "${1:-}" = "clean" ]; then
    rm -rf build-ps1
fi

"$docker_cmd" run --rm --platform linux/amd64 \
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

