#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/.."

./scripts/run-host-tests.sh
./scripts/build-ps1.sh clean
./scripts/make-cd-image.sh
./scripts/validate-artifacts.sh

