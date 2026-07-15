#!/usr/bin/env bash
# Publish already-built PS1 artifacts to the public Zoomies download repository.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(dirname "$SCRIPT_DIR")"
PUBLIC_REPO="${ZOOMIES_PUBLIC_REPO:-huntergdavis/zoomies}"
TAG_NAME=""
NOTES_FILE=""

die() {
    echo "ERROR: $*" >&2
    exit 1
}

while [[ $# -gt 0 ]]; do
    case "$1" in
        --tag)
            [[ $# -ge 2 ]] || die "--tag requires a value"
            TAG_NAME="$2"
            shift 2
            ;;
        --notes-file)
            [[ $# -ge 2 ]] || die "--notes-file requires a path"
            NOTES_FILE="$2"
            shift 2
            ;;
        *)
            die "unknown option: $1"
            ;;
    esac
done

for command in gh grep realpath sha256sum zip; do
    command -v "$command" >/dev/null 2>&1 || die "missing command: $command"
done
gh auth status >/dev/null 2>&1 || die "gh is not authenticated"

cd "$PROJECT_DIR"
[[ -f Zoomies.bin ]] || die "missing Zoomies.bin; build and validate first"
[[ -f Zoomies.cue ]] || die "missing Zoomies.cue; build and validate first"
[[ -f assets/branding/Zoomies-cover.png ]] || die "missing Zoomies cover art"
if [[ -z "$TAG_NAME" ]]; then
    [[ -f VERSION ]] || die "missing VERSION"
    TAG_NAME="v$(tr -d '[:space:]' < VERSION)-ps1"
fi
[[ "$TAG_NAME" =~ ^v[0-9]+\.[0-9]+\.[0-9]+-ps1$ ]] \
    || die "tag must match vX.Y.Z-ps1"

if [[ -n "$NOTES_FILE" ]]; then
    NOTES_FILE="$(realpath "$NOTES_FILE")"
    [[ -f "$NOTES_FILE" ]] || die "notes file not found: $NOTES_FILE"
fi

STAGING_DIR="$(mktemp -d "${TMPDIR:-/tmp}/zoomies-public.XXXXXX")"
trap 'rm -rf "$STAGING_DIR"' EXIT
cp Zoomies.bin Zoomies.cue "$STAGING_DIR/"
cp assets/branding/Zoomies-cover.png "$STAGING_DIR/"
(
    cd "$STAGING_DIR"
    sha256sum Zoomies.bin Zoomies.cue Zoomies-cover.png > SHA256SUMS.txt
    zip -9 zoomies-ps1.zip Zoomies.bin Zoomies.cue Zoomies-cover.png SHA256SUMS.txt
)

if [[ -z "$NOTES_FILE" ]]; then
    NOTES_FILE="$STAGING_DIR/RELEASE_NOTES.md"
    {
        printf '# Zoomies %s\n\n' "$TAG_NAME"
        cat <<'EOF'
Run across the rooftops as Munchii through four eras of graphics and music.

Download `zoomies-ps1.zip`, or download `Zoomies.bin` and `Zoomies.cue`
separately and keep them in the same directory.

`Zoomies-cover.png` is included for emulator libraries. DuckStation keys this
game by serial `ZOOM-00001`.

A PlayStation BIOS is not included.
EOF
    } > "$NOTES_FILE"
fi

ASSETS=(
    "$STAGING_DIR/Zoomies.bin"
    "$STAGING_DIR/Zoomies.cue"
    "$STAGING_DIR/Zoomies-cover.png"
    "$STAGING_DIR/SHA256SUMS.txt"
    "$STAGING_DIR/zoomies-ps1.zip"
)

if gh release view "$TAG_NAME" --repo "$PUBLIC_REPO" >/dev/null 2>&1; then
    gh release upload "$TAG_NAME" "${ASSETS[@]}" \
        --repo "$PUBLIC_REPO" --clobber
    gh release edit "$TAG_NAME" --repo "$PUBLIC_REPO" \
        --title "Zoomies $TAG_NAME" --notes-file "$NOTES_FILE" \
        --prerelease=false --draft=false
else
    gh release create "$TAG_NAME" "${ASSETS[@]}" \
        --repo "$PUBLIC_REPO" --target main \
        --title "Zoomies $TAG_NAME" --notes-file "$NOTES_FILE"
fi

EXPECTED=(Zoomies.bin Zoomies.cue Zoomies-cover.png SHA256SUMS.txt zoomies-ps1.zip)
PUBLISHED="$(gh release view "$TAG_NAME" --repo "$PUBLIC_REPO" \
    --json assets --jq '.assets[].name')"
for asset in "${EXPECTED[@]}"; do
    grep -Fxq "$asset" <<< "$PUBLISHED" \
        || die "public release is missing $asset"
done

gh release view "$TAG_NAME" --repo "$PUBLIC_REPO" --json url --jq .url
