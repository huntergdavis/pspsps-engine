#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/.."

docker_cmd="${DOCKER:-docker}"
image="${PSPSPS_PS1_IMAGE:-pspsps-engine-ps1-dev:amd64}"

if ! command -v "$docker_cmd" >/dev/null 2>&1; then
    echo "Docker command not found: $docker_cmd" >&2
    exit 127
fi

rm -f pspsps.bin pspsps.cue

"$docker_cmd" run --rm --platform linux/amd64 \
    -v "$PWD":/project \
    "$image" \
    bash -lc "cd /project && mkpsxiso -y config/ps1/cd_layout.xml"

test -f pspsps.bin
test -f pspsps.cue
ls -lh pspsps.bin pspsps.cue

