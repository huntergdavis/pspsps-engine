#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/.."

# shellcheck source=./docker-common.sh
source scripts/docker-common.sh
docker_init

image="${PSPSPS_PS1_IMAGE:-pspsps-engine-ps1-dev:amd64}"

"${DOCKER_CMD[@]}" build \
    --platform linux/amd64 \
    -f config/ps1/Dockerfile.ps1 \
    -t "$image" \
    .
