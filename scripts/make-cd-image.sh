#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/.."

assets_ready=0
case "${1:-}" in
    --assets-ready)
        assets_ready=1
        shift
        ;;
    "") ;;
    *)
        echo "Usage: $0 [--assets-ready]" >&2
        exit 2
        ;;
esac
[[ $# -eq 0 ]] || { echo "Usage: $0 [--assets-ready]" >&2; exit 2; }

# shellcheck source=./docker-common.sh
source scripts/docker-common.sh
docker_init

image="${PSPSPS_PS1_IMAGE:-pspsps-engine-ps1-dev:amd64}"
container_user="$(id -u):$(id -g)"

rm -f pspsps.bin pspsps.cue

if [[ "$assets_ready" = "0" ]]; then
    ./scripts/build-assets.sh
else
    test -f build-assets/COMMON.P2D
    test -f build-assets/LEVEL001.P2D
    test -f src/ps1/generated/p3_ps1_audio_bank.c
    test -f src/ps1/generated/p3_ps1_audio_bank.h
fi
./scripts/prepare-zoomies-xa.sh

"${DOCKER_CMD[@]}" run --rm --platform linux/amd64 \
    --user "$container_user" \
    -v "$PWD":/project \
    "$image" \
    bash -lc "cd /project && mkpsxiso -y config/ps1/cd_layout.xml"

test -f pspsps.bin
test -f pspsps.cue
ls -lh pspsps.bin pspsps.cue
