#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/.."

# shellcheck source=./docker-common.sh
source scripts/docker-common.sh
docker_init

image="${PSPSPS_PS1_IMAGE:-pspsps-engine-ps1-dev:amd64}"
container_user="$(id -u):$(id -g)"

rm -f pspsps.bin pspsps.cue

./scripts/build-assets.sh
./scripts/prepare-zoomies-xa.sh

"${DOCKER_CMD[@]}" run --rm --platform linux/amd64 \
    --user "$container_user" \
    -v "$PWD":/project \
    "$image" \
    bash -lc "cd /project && mkpsxiso -y config/ps1/cd_layout.xml"

test -f pspsps.bin
test -f pspsps.cue
ls -lh pspsps.bin pspsps.cue
