#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/.."

docker_cmd="${DOCKER:-docker}"
image="${PSPSPS_PS1_IMAGE:-pspsps-engine-ps1-dev:amd64}"

if ! command -v "$docker_cmd" >/dev/null 2>&1; then
    echo "Docker command not found: $docker_cmd" >&2
    exit 127
fi

"$docker_cmd" build \
    --platform linux/amd64 \
    -f config/ps1/Dockerfile.ps1 \
    -t "$image" \
    .

