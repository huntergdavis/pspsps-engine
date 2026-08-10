#!/usr/bin/env bash
# Build, version, tag, and publish a Zoomies PS1 release.
set -euo pipefail

if [ "$(id -u)" = "0" ]; then
    echo "ERROR: Do not run this script as root/sudo." >&2
    exit 1
fi

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(dirname "$SCRIPT_DIR")"
VERSION_FILE="$PROJECT_DIR/VERSION"
VERSION_HEADER="$PROJECT_DIR/src/core/p3_version.h"
RELEASE_DIR="$PROJECT_DIR/release"

die() {
    echo "ERROR: $*" >&2
    exit 1
}

usage() {
    cat <<'EOF'
Usage: ./scripts/release.sh [--version X.Y.Z] [--notes-file PATH]
                            [--prerelease|--stable] [message ...]
       RELEASE_VERSION=X.Y.Z ./scripts/release.sh [message ...]

With no explicit version, increments the patch version (0.1.0 -> 0.1.1).
The optional notes file supplies the release highlights/known-limitations body.
Versions below 1.0 publish as GitHub prereleases unless --stable is supplied.
EOF
}

REQUESTED_VERSION="${RELEASE_VERSION:-}"
NOTES_FILE=""
RELEASE_MODE="auto"
MESSAGE_PARTS=()
while [[ $# -gt 0 ]]; do
    case "$1" in
        --version)
            [[ $# -ge 2 ]] || die "--version requires X.Y.Z"
            REQUESTED_VERSION="$2"
            shift 2
            ;;
        --version=*)
            REQUESTED_VERSION="${1#--version=}"
            shift
            ;;
        --notes-file)
            [[ $# -ge 2 ]] || die "--notes-file requires a path"
            NOTES_FILE="$2"
            shift 2
            ;;
        --notes-file=*)
            NOTES_FILE="${1#--notes-file=}"
            shift
            ;;
        --prerelease)
            RELEASE_MODE="prerelease"
            shift
            ;;
        --stable)
            RELEASE_MODE="stable"
            shift
            ;;
        -h|--help)
            usage
            exit 0
            ;;
        --*)
            die "unknown option: $1"
            ;;
        *)
            MESSAGE_PARTS+=("$1")
            shift
            ;;
    esac
done

for command in awk cmake ctest ffmpeg ffprobe git gh grep python3 sha256sum; do
    command -v "$command" >/dev/null 2>&1 || die "missing required command: $command"
done
git lfs version >/dev/null 2>&1 || die "missing required command: git lfs"

cd "$PROJECT_DIR"

[[ -f "$VERSION_FILE" ]] || die "VERSION file not found"
CURRENT_VERSION="$(tr -d '[:space:]' < "$VERSION_FILE")"
SEMVER_PATTERN='^(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)$'
[[ "$CURRENT_VERSION" =~ $SEMVER_PATTERN ]] \
    || die "VERSION must contain X.Y.Z, got '$CURRENT_VERSION'"

IFS='.' read -r MAJOR MINOR PATCH <<< "$CURRENT_VERSION"
if [[ -n "$REQUESTED_VERSION" ]]; then
    NEW_VERSION="$REQUESTED_VERSION"
else
    NEW_VERSION="$MAJOR.$MINOR.$((10#$PATCH + 1))"
fi
[[ "$NEW_VERSION" =~ $SEMVER_PATTERN ]] \
    || die "release version must be X.Y.Z, got '$NEW_VERSION'"

python3 - "$CURRENT_VERSION" "$NEW_VERSION" <<'PY'
import sys

current = tuple(int(part) for part in sys.argv[1].split("."))
new = tuple(int(part) for part in sys.argv[2].split("."))
if new <= current:
    raise SystemExit(f"ERROR: release version must increase: {sys.argv[1]} -> {sys.argv[2]}")
PY

TAG_NAME="v${NEW_VERSION}-ps1"
NOTES_REL="docs/releases/${TAG_NAME}.md"
NOTES_PATH="$PROJECT_DIR/$NOTES_REL"
[[ ! -e "$NOTES_PATH" ]] || die "release notes already exist: $NOTES_REL"
NEW_MAJOR="${NEW_VERSION%%.*}"
if [[ "$RELEASE_MODE" = "auto" ]]; then
    if [[ "$NEW_MAJOR" = "0" ]]; then
        RELEASE_MODE="prerelease"
    else
        RELEASE_MODE="stable"
    fi
fi
if [[ ${#MESSAGE_PARTS[@]} -gt 0 ]]; then
    RELEASE_MESSAGE="${MESSAGE_PARTS[*]}"
else
    RELEASE_MESSAGE="Zoomies PS1 preview"
fi

if [[ -n "$NOTES_FILE" ]]; then
    [[ -f "$NOTES_FILE" ]] || die "release notes file not found: $NOTES_FILE"
    NOTES_FILE="$(python3 - "$NOTES_FILE" <<'PY'
from pathlib import Path
import sys
print(Path(sys.argv[1]).resolve())
PY
)"
    case "$NOTES_FILE" in
        "$RELEASE_DIR"/*) die "release notes input cannot be inside $RELEASE_DIR" ;;
    esac
    [[ "$NOTES_FILE" != "$NOTES_PATH" ]] \
        || die "release notes input cannot be the generated notes path"
fi

echo "Zoomies PS1 release"
echo "  current: $CURRENT_VERSION"
echo "  next:    $NEW_VERSION"
echo "  tag:     $TAG_NAME"
echo "  channel: $RELEASE_MODE"

[[ -z "$(git status --porcelain --untracked-files=all)" ]] \
    || die "working tree is not clean"
CURRENT_BRANCH="$(git symbolic-ref --quiet --short HEAD)" \
    || die "releases require a branch, not detached HEAD"
REQUIRED_BRANCH="${PSPSPS_RELEASE_BRANCH:-zoomies-port}"
RELEASE_MAIN_BRANCH="${PSPSPS_RELEASE_MAIN_BRANCH:-main}"
[[ "$CURRENT_BRANCH" = "$REQUIRED_BRANCH" ]] \
    || die "release branch must be $REQUIRED_BRANCH (set PSPSPS_RELEASE_BRANCH to override)"
UPSTREAM="$(git rev-parse --abbrev-ref --symbolic-full-name '@{upstream}' 2>/dev/null)" \
    || die "current branch has no upstream"
[[ "$UPSTREAM" = "origin/$CURRENT_BRANCH" ]] \
    || die "expected upstream origin/$CURRENT_BRANCH, got $UPSTREAM"

git fetch --quiet origin "$CURRENT_BRANCH" "$RELEASE_MAIN_BRANCH" --tags
read -r AHEAD BEHIND < <(git rev-list --left-right --count "$UPSTREAM...HEAD")
[[ "$AHEAD" = "0" && "$BEHIND" = "0" ]] \
    || die "$CURRENT_BRANCH is not synchronized with $UPSTREAM (remote=$AHEAD local=$BEHIND)"
git merge-base --is-ancestor "origin/$RELEASE_MAIN_BRANCH" HEAD \
    || die "origin/$RELEASE_MAIN_BRANCH has changes not present on $CURRENT_BRANCH; merge main before releasing"

git rev-parse --verify "refs/tags/$TAG_NAME" >/dev/null 2>&1 \
    && die "local tag already exists: $TAG_NAME"
if git ls-remote --exit-code --tags origin "refs/tags/$TAG_NAME" >/dev/null 2>&1; then
    die "remote tag already exists: $TAG_NAME"
fi

gh auth status >/dev/null 2>&1 || die "gh is not authenticated"
GH_REPO="$(gh repo view --json nameWithOwner --jq .nameWithOwner)"
PUBLIC_GH_REPO="${ZOOMIES_PUBLIC_REPO:-huntergdavis/zoomies}"
if gh release view "$TAG_NAME" --repo "$GH_REPO" >/dev/null 2>&1; then
    die "GitHub Release already exists: $TAG_NAME"
fi

SCAMPER_ROOT="$(python3 - "${PSPSPS_SCAMPER_ROOT:-../scamper-engine}" <<'PY'
from pathlib import Path
import sys
print(Path(sys.argv[1]).resolve())
PY
)"
SOUNDTRACK_ARCHIVE_REL="research/audio/decade_soundtrack"
SOUNDTRACK_SOURCE_DIR="$PROJECT_DIR/$SOUNDTRACK_ARCHIVE_REL/sources"
SFX_ARCHIVE_REL="research/audio/sfx"
SFX_SOURCE_DIR="$PROJECT_DIR/$SFX_ARCHIVE_REL/sources"
SFX_MASTER_DIR="$PROJECT_DIR/assets/raw/audio/sfx/mastered"
[[ -d "$SCAMPER_ROOT" ]] || die "missing asset source tree: $SCAMPER_ROOT"
[[ -d "$SOUNDTRACK_SOURCE_DIR" ]] || die "missing Zoomies soundtrack sources: $SOUNDTRACK_SOURCE_DIR"
[[ -d "$SFX_SOURCE_DIR" ]] || die "missing Zoomies SFX sources: $SFX_SOURCE_DIR"
[[ -d "$SFX_MASTER_DIR" ]] || die "missing Zoomies SFX masters: $SFX_MASTER_DIR"

(cd "$SCAMPER_ROOT" && sha256sum --check "$PROJECT_DIR/config/ps1/scamper_asset_sources.sha256") \
    || die "Scamper asset sources do not match their approved hashes"
(cd "$SOUNDTRACK_SOURCE_DIR" && sha256sum --check "$PROJECT_DIR/config/ps1/zoomies_soundtrack_sources.sha256") \
    || die "Zoomies soundtrack sources do not match their approved hashes"
(cd "$SFX_SOURCE_DIR" && sha256sum --check "$PROJECT_DIR/config/ps1/zoomies_sfx_sources.sha256") \
    || die "Zoomies SFX sources do not match their approved hashes"
(cd "$SFX_MASTER_DIR" && sha256sum --check "$PROJECT_DIR/config/ps1/zoomies_sfx_masters.sha256") \
    || die "Zoomies SFX masters do not match their approved hashes"
ARCHIVE_METADATA=(
    .gitattributes
    "$SOUNDTRACK_ARCHIVE_REL/README.md"
    "$SOUNDTRACK_ARCHIVE_REL/ATTRIBUTION.md"
    "$SOUNDTRACK_ARCHIVE_REL/SOURCES.tsv"
    "$SOUNDTRACK_ARCHIVE_REL/playlists/LEVEL4_MODERN_AUDITIONS.m3u"
    "$SOUNDTRACK_ARCHIVE_REL/playlists/LOCKED_LEVELS_1_TO_3.m3u"
    "$SOUNDTRACK_ARCHIVE_REL/playlists/RECOMMENDED_AUDITION.m3u"
)
for archive_path in "${ARCHIVE_METADATA[@]}"; do
    git ls-files --error-unmatch -- "$archive_path" >/dev/null 2>&1 \
        || die "soundtrack archive metadata is not tracked: $archive_path"
done
while IFS=$'\t' read -r source_rel expected_sha; do
    source_path="$SOUNDTRACK_ARCHIVE_REL/$source_rel"
    git ls-files --error-unmatch -- "$source_path" >/dev/null 2>&1 \
        || die "soundtrack research source is not tracked: $source_path"
    [[ "$(git check-attr filter -- "$source_path")" = "$source_path: filter: lfs" ]] \
        || die "soundtrack research source is not tracked by Git LFS: $source_path"
    git cat-file -p "HEAD:$source_path" | grep -Fqx 'version https://git-lfs.github.com/spec/v1' \
        || die "soundtrack research source is not stored as an LFS pointer in HEAD: $source_path"
    [[ "$(sha256sum "$source_path" | awk '{print $1}')" = "$expected_sha" ]] \
        || die "soundtrack research source hash mismatch: $source_path"
done < <(awk -F '\t' 'NR > 1 { print $2 "\t" $8 }' "$SOUNDTRACK_ARCHIVE_REL/SOURCES.tsv")
SFX_ARCHIVE_METADATA=(
    "$SFX_ARCHIVE_REL/README.md"
    "$SFX_ARCHIVE_REL/ATTRIBUTION.md"
    "$SFX_ARCHIVE_REL/SOURCES.tsv"
    "$SFX_ARCHIVE_REL/licenses/Kenney-Digital-Audio-License.txt"
    "$SFX_ARCHIVE_REL/licenses/Kenney-Impact-Sounds-License.txt"
    "$SFX_ARCHIVE_REL/licenses/Kenney-Interface-Sounds-License.txt"
    "$SFX_ARCHIVE_REL/licenses/Kenney-Music-Jingles-License.txt"
    docs/SOUND_EFFECTS_CREDITS.md
)
for archive_path in "${SFX_ARCHIVE_METADATA[@]}"; do
    git ls-files --error-unmatch -- "$archive_path" >/dev/null 2>&1 \
        || die "SFX archive metadata is not tracked: $archive_path"
done
while IFS=$'\t' read -r source_rel expected_sha; do
    source_path="$SFX_ARCHIVE_REL/$source_rel"
    git ls-files --error-unmatch -- "$source_path" >/dev/null 2>&1 \
        || die "SFX research source is not tracked: $source_path"
    [[ "$(git check-attr filter -- "$source_path")" = "$source_path: filter: lfs" ]] \
        || die "SFX research source is not tracked by Git LFS: $source_path"
    git cat-file -p "HEAD:$source_path" | grep -Fqx 'version https://git-lfs.github.com/spec/v1' \
        || die "SFX research source is not stored as an LFS pointer in HEAD: $source_path"
    [[ "$(sha256sum "$source_path" | awk '{print $1}')" = "$expected_sha" ]] \
        || die "SFX research source hash mismatch: $source_path"
done < <(awk -F '\t' 'NR > 1 { print $4 "\t" $10 }' "$SFX_ARCHIVE_REL/SOURCES.tsv")
while read -r expected_sha master_name; do
    master_path="assets/raw/audio/sfx/mastered/$master_name"
    git ls-files --error-unmatch -- "$master_path" >/dev/null 2>&1 \
        || die "SFX master is not tracked: $master_path"
    [[ "$(git check-attr filter -- "$master_path")" = "$master_path: filter: lfs" ]] \
        || die "SFX master is not tracked by Git LFS: $master_path"
    git cat-file -p "HEAD:$master_path" | grep -Fqx 'version https://git-lfs.github.com/spec/v1' \
        || die "SFX master is not stored as an LFS pointer in HEAD: $master_path"
    [[ "$(sha256sum "$master_path" | awk '{print $1}')" = "$expected_sha" ]] \
        || die "SFX master hash mismatch: $master_path"
done < config/ps1/zoomies_sfx_masters.sha256
git -c lfs.fetchexclude= lfs fsck --objects --pointers HEAD \
    || die "Git LFS objects failed integrity checks"
SCAMPER_COMMIT="$(git -C "$SCAMPER_ROOT" rev-parse HEAD 2>/dev/null)" \
    || die "Scamper asset source must be a git checkout"

python3 - <<'PY'
import numpy  # noqa: F401
from PIL import Image  # noqa: F401
PY

export BUILD_DIR="$PROJECT_DIR/build-host"
export PSPSPS_ASSET_OUT_DIR="$PROJECT_DIR/build-assets"
export PSPSPS_PADSCRIPT=0
PS1_IMAGE_TAG="pspsps-engine-ps1-dev:amd64"
export PSPSPS_PS1_IMAGE="$PS1_IMAGE_TAG"
export PSPSPS_SCAMPER_ROOT="$SCAMPER_ROOT"
export PSPSPS_PSXAVENC_REF="82f3871c5fe5e82e71016a6636aba25ddddf2ca8"
export PSPSPS_XA_INTERLEAVER_REF="af5aac63491fd20fca075227ffe720bd4ecc94eb"
export PSPSPS_VGMSTREAM_REF="79fda53d6887e4a3dfe962c65c2e9291792da2fc"
export PSPSPS_XA_TOOL_BIN_DIR="scratch/tools"
export PSPSPS_XA_TOOL_SRC_DIR="scratch/tool-src"
export ZOOMIES_XA_FILE_NUMBER=1
export ZOOMIES_SOUNDTRACK_SOURCE_DIR="$SOUNDTRACK_SOURCE_DIR"
export ZOOMIES_XA_BITS_PER_SAMPLE=8
export ZOOMIES_XA_LOOP_SECONDS=256
export ZOOMIES_XA_OUT_DIR="$PROJECT_DIR/build-assets/music/xa"
export ZOOMIES_XA_SAMPLE_RATE=37800
export ZOOMIES_XA_STRIDE=4

# shellcheck source=./docker-common.sh
source scripts/docker-common.sh
docker_init
PS1_IMAGE_ID="$(
    "${DOCKER_CMD[@]}" image inspect "$PSPSPS_PS1_IMAGE" --format '{{.Id}}'
)" || die "missing PS1 build image: $PSPSPS_PS1_IMAGE"
export PSPSPS_PS1_IMAGE="$PS1_IMAGE_ID"

# Rebuild both XA tools from their pinned source commits before version files
# are touched. The release then reuses these exact binaries during encoding.
export PSPSPS_REBUILD_XA_TOOLS=1
./scripts/ensure-xa-tools.sh
export PSPSPS_REBUILD_XA_TOOLS=0
PSXAVENC_SHA256="$(sha256sum scratch/tools/psxavenc | awk '{print $1}')"
XA_INTERLEAVER_SHA256="$(sha256sum scratch/tools/xa-interleaver | awk '{print $1}')"
VGMSTREAM_SHA256="$(sha256sum scratch/tools/vgmstream-cli | awk '{print $1}')"
./scripts/prepare-zoomies-sfx.sh --check

ORIGINAL_HEAD="$(git rev-parse HEAD)"
ROLLBACK_DIR="$(mktemp -d "${TMPDIR:-/tmp}/pspsps-release.XXXXXX")"
cp "$VERSION_FILE" "$ROLLBACK_DIR/VERSION"
cp "$VERSION_HEADER" "$ROLLBACK_DIR/p3_version.h"

release_cleanup() {
    local status="$?"
    local current_head
    current_head="$(git rev-parse HEAD 2>/dev/null || true)"
    if [[ "$status" -ne 0 && "$current_head" = "$ORIGINAL_HEAD" ]]; then
        git restore --staged -- VERSION src/core/p3_version.h >/dev/null 2>&1 || true
        git restore --staged -- "$NOTES_REL" >/dev/null 2>&1 || true
        cp "$ROLLBACK_DIR/VERSION" "$VERSION_FILE" || true
        cp "$ROLLBACK_DIR/p3_version.h" "$VERSION_HEADER" || true
        rm -f "$NOTES_PATH"
        echo "Release failed before commit; restored VERSION and p3_version.h." >&2
    elif [[ "$status" -ne 0 ]]; then
        echo "Release failed after creating its source commit; inspect tag/release state before retrying." >&2
    fi
    rm -rf "$ROLLBACK_DIR"
    return "$status"
}
trap release_cleanup EXIT

python3 - "$VERSION_FILE" "$VERSION_HEADER" "$CURRENT_VERSION" <<'PY'
from pathlib import Path
import re
import sys

version_file = Path(sys.argv[1])
header_path = Path(sys.argv[2])
expected = sys.argv[3]
major, minor, patch = expected.split(".")
if version_file.read_text(encoding="utf-8").strip() != expected:
    raise SystemExit("ERROR: VERSION changed during release preflight")
header = header_path.read_text(encoding="utf-8")
patterns = {
    "major": (r"^#define P3_VERSION_MAJOR (\d+)$", major),
    "minor": (r"^#define P3_VERSION_MINOR (\d+)$", minor),
    "patch": (r"^#define P3_VERSION_PATCH (\d+)$", patch),
    "string": (r'^#define P3_VERSION_STRING "([0-9]+\.[0-9]+\.[0-9]+)"$', expected),
}
for label, (pattern, wanted) in patterns.items():
    match = re.search(pattern, header, re.MULTILINE)
    if match is None or match.group(1) != wanted:
        raise SystemExit(f"ERROR: {header_path} {label} does not match VERSION={expected}")
PY

echo
echo "=== Step 1: Bumping compiled version ==="
python3 - "$VERSION_FILE" "$VERSION_HEADER" "$NEW_VERSION" <<'PY'
from pathlib import Path
import re
import sys

version_path = Path(sys.argv[1])
header_path = Path(sys.argv[2])
version = sys.argv[3]
major, minor, patch = version.split(".")
header = header_path.read_text(encoding="utf-8")
replacements = (
    (r"^#define P3_VERSION_MAJOR \d+$", f"#define P3_VERSION_MAJOR {major}"),
    (r"^#define P3_VERSION_MINOR \d+$", f"#define P3_VERSION_MINOR {minor}"),
    (r"^#define P3_VERSION_PATCH \d+$", f"#define P3_VERSION_PATCH {patch}"),
    (r'^#define P3_VERSION_STRING "[0-9]+\.[0-9]+\.[0-9]+"$',
     f'#define P3_VERSION_STRING "{version}"'),
)
for pattern, replacement in replacements:
    header, count = re.subn(pattern, replacement, header, count=1, flags=re.MULTILINE)
    if count != 1:
        raise SystemExit(f"ERROR: version field not found exactly once: {pattern}")
version_path.write_text(version + "\n", encoding="utf-8")
header_path.write_text(header, encoding="utf-8")
PY

echo
echo "=== Step 2: Full asset, host-test, PS1, and disc build ==="
./scripts/build-all.sh

grep -q 'P3_EMBEDDED_PAD_SCRIPT.*= "";' src/ps1/p3_padscript_embedded.h \
    || die "release executable contains an embedded pad script"
grep -aFq "$NEW_VERSION" build-ps1/pspsps.exe \
    || die "release executable does not contain version $NEW_VERSION"

echo
echo "=== Step 3: Packaging artifacts and release notes ==="
STAGING_DIR="$RELEASE_DIR/$TAG_NAME"
rm -rf "$STAGING_DIR"
mkdir -p "$STAGING_DIR" docs/releases
cp Zoomies.bin Zoomies.cue "$STAGING_DIR/"
cp assets/branding/Zoomies-cover.png "$STAGING_DIR/"
(cd "$STAGING_DIR" && sha256sum Zoomies.bin Zoomies.cue Zoomies-cover.png > SHA256SUMS.txt)
SHA256_BIN="$(sha256sum "$STAGING_DIR/Zoomies.bin" | awk '{print $1}')"
SHA256_CUE="$(sha256sum "$STAGING_DIR/Zoomies.cue" | awk '{print $1}')"
SHA256_COVER="$(sha256sum "$STAGING_DIR/Zoomies-cover.png" | awk '{print $1}')"
SHA256_EXE="$(sha256sum build-ps1/pspsps.exe | awk '{print $1}')"
RELEASE_DATE="$(date +%F)"

{
    printf '# Zoomies %s\n\n' "$TAG_NAME"
    printf 'Released %s.\n\n' "$RELEASE_DATE"
    if [[ -n "$NOTES_FILE" ]]; then
        cat "$NOTES_FILE"
        printf '\n'
    else
        printf '%s\n\n' "$RELEASE_MESSAGE"
        printf '## Changes\n\n'
        PREVIOUS_TAG="$(git describe --tags --abbrev=0 --match 'v*-ps1' HEAD 2>/dev/null || true)"
        if [[ -n "$PREVIOUS_TAG" ]]; then
            # The single quotes preserve Markdown backticks for git's formatter.
            # shellcheck disable=SC2016
            git log --format='- %s (`%h`)' "$PREVIOUS_TAG..HEAD"
        else
            # shellcheck disable=SC2016
            git log --max-count=30 --format='- %s (`%h`)' HEAD
        fi
        printf '\n'
    fi
    cat <<EOF
## Download

Download both \`Zoomies.bin\` and \`Zoomies.cue\`, keep them together in the
same directory, and open \`Zoomies.cue\` in DuckStation or another PS1 emulator.
\`Zoomies-cover.png\` is also stored on the disc as \`COVER.PNG\`; DuckStation
users can place it in their cover directory under the serial \`ZOOM-00001\`.

## SHA-256

\`Zoomies.bin\`: \`$SHA256_BIN\`

\`Zoomies.cue\`: \`$SHA256_CUE\`

\`Zoomies-cover.png\`: \`$SHA256_COVER\`

## Music credits

Recording provenance and rights notes are maintained in
[\`docs/MUSIC_CREDITS.md\`](https://github.com/$PUBLIC_GH_REPO/blob/main/docs/MUSIC_CREDITS.md).

## Sound effects credits

Event-sound provenance, modifications, and CC0 source links are maintained in
[\`docs/SOUND_EFFECTS_CREDITS.md\`](https://github.com/$PUBLIC_GH_REPO/blob/main/docs/SOUND_EFFECTS_CREDITS.md).

## Physics credits

Debris physics is a fixed-point port of Kazade's picophysics (CC0);
provenance, ported scope, and author support links are maintained in
[\`docs/PHYSICS_CREDITS.md\`](https://github.com/$PUBLIC_GH_REPO/blob/main/docs/PHYSICS_CREDITS.md).
EOF
} > "$NOTES_PATH"
cp "$NOTES_PATH" "$STAGING_DIR/RELEASE_NOTES.md"

mapfile -t CHANGED_PATHS < <(
    {
        git diff --name-only
        git ls-files --others --exclude-standard
    } | sort -u
)
for path in "${CHANGED_PATHS[@]}"; do
    case "$path" in
        VERSION|src/core/p3_version.h|"$NOTES_REL") ;;
        *) die "release build changed unexpected path: $path" ;;
    esac
done
git diff --check

echo
echo "=== Step 4: Committing and tagging source ==="
git add VERSION src/core/p3_version.h "$NOTES_REL"
git diff --cached --check
git commit -m "release: $TAG_NAME - $RELEASE_MESSAGE"
git tag -a "$TAG_NAME" -m "$RELEASE_MESSAGE" HEAD

echo
RELEASE_COMMIT="$(git rev-parse HEAD)"
echo "=== Step 5: Atomically pushing release branch, main, and tag ==="
git -c lfs.fetchexclude= lfs fsck --objects --pointers "$RELEASE_COMMIT" \
    || die "release commit Git LFS objects failed integrity checks"
git lfs push origin "$RELEASE_COMMIT" \
    || die "failed to upload release commit Git LFS objects"
PUSH_REFS=(
    "$RELEASE_COMMIT:refs/heads/$CURRENT_BRANCH"
    "refs/tags/$TAG_NAME:refs/tags/$TAG_NAME"
)
if [[ "$RELEASE_MAIN_BRANCH" != "$CURRENT_BRANCH" ]]; then
    PUSH_REFS+=("$RELEASE_COMMIT:refs/heads/$RELEASE_MAIN_BRANCH")
fi
git push --atomic origin "${PUSH_REFS[@]}"
git fetch --quiet origin "$CURRENT_BRANCH" "$RELEASE_MAIN_BRANCH"
[[ "$(git rev-parse "origin/$CURRENT_BRANCH")" = "$RELEASE_COMMIT" ]] \
    || die "origin/$CURRENT_BRANCH did not reach release commit $RELEASE_COMMIT"
[[ "$(git rev-parse "origin/$RELEASE_MAIN_BRANCH")" = "$RELEASE_COMMIT" ]] \
    || die "origin/$RELEASE_MAIN_BRANCH did not reach release commit $RELEASE_COMMIT"

SCAMPER_SOURCE_MANIFEST_SHA256="$(sha256sum config/ps1/scamper_asset_sources.sha256 | awk '{print $1}')"
XA_SOURCE_MANIFEST_SHA256="$(sha256sum config/ps1/zoomies_xa_sources.sha256 | awk '{print $1}')"
SOUNDTRACK_SOURCE_MANIFEST_SHA256="$(sha256sum config/ps1/zoomies_soundtrack_sources.sha256 | awk '{print $1}')"
SFX_SOURCE_MANIFEST_SHA256="$(sha256sum config/ps1/zoomies_sfx_sources.sha256 | awk '{print $1}')"
SFX_MASTER_MANIFEST_SHA256="$(sha256sum config/ps1/zoomies_sfx_masters.sha256 | awk '{print $1}')"
XA_EXPECTED_MANIFEST_SHA256="$(sha256sum config/ps1/zoomies_xa_expected.sha256 | awk '{print $1}')"
XA_DISC_EXPECTED_MANIFEST_SHA256="$(sha256sum config/ps1/zoomies_xa_disc_expected.sha256 | awk '{print $1}')"
cat > "$STAGING_DIR/BUILDINFO.txt" <<EOF
project=pspsps-engine
version=$NEW_VERSION
tag=$TAG_NAME
commit=$RELEASE_COMMIT
branch=$CURRENT_BRANCH
main_branch=$RELEASE_MAIN_BRANCH
release_date=$RELEASE_DATE
pspsps_exe_sha256=$SHA256_EXE
ps1_image_tag=$PS1_IMAGE_TAG
ps1_image_id=$PS1_IMAGE_ID
scamper_commit=$SCAMPER_COMMIT
scamper_source_manifest_sha256=$SCAMPER_SOURCE_MANIFEST_SHA256
xa_source_manifest_sha256=$XA_SOURCE_MANIFEST_SHA256
soundtrack_source_manifest_sha256=$SOUNDTRACK_SOURCE_MANIFEST_SHA256
sfx_source_manifest_sha256=$SFX_SOURCE_MANIFEST_SHA256
sfx_master_manifest_sha256=$SFX_MASTER_MANIFEST_SHA256
xa_expected_manifest_sha256=$XA_EXPECTED_MANIFEST_SHA256
xa_disc_expected_manifest_sha256=$XA_DISC_EXPECTED_MANIFEST_SHA256
psxavenc_ref=$PSPSPS_PSXAVENC_REF
psxavenc_sha256=$PSXAVENC_SHA256
xa_interleaver_ref=$PSPSPS_XA_INTERLEAVER_REF
xa_interleaver_sha256=$XA_INTERLEAVER_SHA256
vgmstream_ref=$PSPSPS_VGMSTREAM_REF
vgmstream_sha256=$VGMSTREAM_SHA256
xa_sample_rate=$ZOOMIES_XA_SAMPLE_RATE
xa_bits_per_sample=$ZOOMIES_XA_BITS_PER_SAMPLE
xa_interleave_stride=$ZOOMIES_XA_STRIDE
xa_loop_seconds=$ZOOMIES_XA_LOOP_SECONDS
EOF

echo
echo "=== Step 6: Publishing GitHub Release ==="
RELEASE_ASSETS=(
    "$STAGING_DIR/Zoomies.bin"
    "$STAGING_DIR/Zoomies.cue"
    "$STAGING_DIR/Zoomies-cover.png"
    "$STAGING_DIR/SHA256SUMS.txt"
    "$STAGING_DIR/BUILDINFO.txt"
)
CHANNEL_ARGS=()
if [[ "$RELEASE_MODE" = "prerelease" ]]; then
    CHANNEL_ARGS+=(--prerelease)
fi

if ! gh release create "$TAG_NAME" "${RELEASE_ASSETS[@]}" \
    --repo "$GH_REPO" \
    --draft \
    "${CHANNEL_ARGS[@]}" \
    --verify-tag \
    --title "Zoomies $TAG_NAME" \
    --notes-file "$NOTES_PATH"; then
    if gh release view "$TAG_NAME" --repo "$GH_REPO" >/dev/null 2>&1; then
        echo "Release draft exists; repairing its assets after the interrupted upload." >&2
        gh release upload "$TAG_NAME" "${RELEASE_ASSETS[@]}" \
            --repo "$GH_REPO" --clobber
        gh release edit "$TAG_NAME" --repo "$GH_REPO" \
            --title "Zoomies $TAG_NAME" --notes-file "$NOTES_PATH"
    else
        echo "The source commit and tag were pushed, but no GitHub Release was created." >&2
        echo "Retry with: gh release create $TAG_NAME $STAGING_DIR/* --repo $GH_REPO --draft ${CHANNEL_ARGS[*]} --verify-tag --notes-file $NOTES_REL" >&2
        exit 1
    fi
fi

EXPECTED_ASSETS=(Zoomies.bin Zoomies.cue Zoomies-cover.png SHA256SUMS.txt BUILDINFO.txt)
PUBLISHED_ASSETS="$(gh release view "$TAG_NAME" --repo "$GH_REPO" \
    --json assets --jq '.assets[].name')"
MISSING_ASSET=0
for asset in "${EXPECTED_ASSETS[@]}"; do
    if ! grep -Fxq "$asset" <<< "$PUBLISHED_ASSETS"; then
        MISSING_ASSET=1
    fi
done
if [[ "$MISSING_ASSET" = "1" ]]; then
    gh release upload "$TAG_NAME" "${RELEASE_ASSETS[@]}" --repo "$GH_REPO" --clobber
    PUBLISHED_ASSETS="$(gh release view "$TAG_NAME" --repo "$GH_REPO" \
        --json assets --jq '.assets[].name')"
fi
for asset in "${EXPECTED_ASSETS[@]}"; do
    grep -Fxq "$asset" <<< "$PUBLISHED_ASSETS" \
        || die "release draft is missing asset after repair: $asset"
done

gh release edit "$TAG_NAME" --repo "$GH_REPO" --draft=false \
    --title "Zoomies $TAG_NAME" --notes-file "$NOTES_PATH"

read -r FINAL_DRAFT FINAL_PRERELEASE RELEASE_URL < <(
    gh release view "$TAG_NAME" --repo "$GH_REPO" \
        --json isDraft,isPrerelease,url \
        --jq '[.isDraft, .isPrerelease, .url] | @tsv'
)
[[ "$FINAL_DRAFT" = "false" ]] || die "GitHub Release remained a draft"
EXPECTED_PRERELEASE=false
[[ "$RELEASE_MODE" = "prerelease" ]] && EXPECTED_PRERELEASE=true
[[ "$FINAL_PRERELEASE" = "$EXPECTED_PRERELEASE" ]] \
    || die "GitHub Release channel does not match $RELEASE_MODE"

echo
echo "Release complete"
echo "  version: $NEW_VERSION"
echo "  tag:     $TAG_NAME"
echo "  commit:  $RELEASE_COMMIT"
echo "  URL:     $RELEASE_URL"

if [[ "${PSPSPS_PUBLISH_PUBLIC_RELEASE:-1}" != "0" ]]; then
    echo
    echo "=== Step 7: Publishing public Zoomies downloads ==="
    "$PROJECT_DIR/scripts/publish-public-zoomies.sh" \
        --tag "$TAG_NAME" --notes-file "$NOTES_PATH"
fi
