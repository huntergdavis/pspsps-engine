#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/.."

python3 tools/gen_munchii_sprite.py --write
python3 tools/gen_bezel.py --write
./scripts/build-assets.sh
./scripts/run-host-tests.sh
./scripts/build-ps1.sh clean
./scripts/make-cd-image.sh --assets-ready
./scripts/validate-artifacts.sh
