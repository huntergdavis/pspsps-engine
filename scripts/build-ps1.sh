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
