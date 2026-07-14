#!/usr/bin/env bash
set -euo pipefail

# One-time authoring step. Normal asset builds consume the reviewed RGBA files
# in assets/raw/effects/cleaned and never invoke Docker or download a model.
ROOT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
SOURCE_DIR="$ROOT_DIR/assets/raw/effects"
OUTPUT_DIR="$SOURCE_DIR/cleaned"
CACHE_DIR="${XDG_CACHE_HOME:-$HOME/.cache}/pspsps-rembg"
IMAGE="danielgatis/rembg@sha256:b6d25e3e65ec7cb3cd6fb00d49447b1c8f13d08b06d27e05b5600af8747fda7a"
MODEL="birefnet-general-lite"

if docker info >/dev/null 2>&1; then
    DOCKER=(docker)
else
    DOCKER=(sudo docker)
fi

command -v magick >/dev/null 2>&1 || {
    echo "ImageMagick 'magick' is required" >&2
    exit 1
}

mkdir -p "$CACHE_DIR" "$OUTPUT_DIR"
TEMP_DIR="$(mktemp -d)"
trap 'rm -rf "$TEMP_DIR"' EXIT

"${DOCKER[@]}" run --rm \
    --user "$(id -u):$(id -g)" \
    -e HOME=/tmp \
    -e NUMBA_DISABLE_JIT=1 \
    -e U2NET_HOME=/models \
    -v "$SOURCE_DIR:/in:ro" \
    -v "$TEMP_DIR:/out" \
    -v "$CACHE_DIR:/models" \
    "$IMAGE" p -m "$MODEL" /in /out

for source in "$TEMP_DIR"/*.png; do
    name="$(basename "$source")"
    magick "$source" \
        \( +clone -alpha extract -threshold 50% \) \
        -alpha off -compose CopyOpacity -composite \
        -define png:color-type=6 "$OUTPUT_DIR/$name"
done

echo "Wrote reviewed-mask candidates to $OUTPUT_DIR"
echo "Inspect every foreground edge before committing them."
