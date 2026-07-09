#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/.."

psxavenc_ref="${PSPSPS_PSXAVENC_REF:-82f3871c5fe5e82e71016a6636aba25ddddf2ca8}"
interleaver_ref="${PSPSPS_XA_INTERLEAVER_REF:-af5aac63491fd20fca075227ffe720bd4ecc94eb}"

src_root="${PSPSPS_XA_TOOL_SRC_DIR:-scratch/tool-src}"
bin_root="${PSPSPS_XA_TOOL_BIN_DIR:-scratch/tools}"
psxavenc_src="$src_root/psxavenc"
interleaver_src="$src_root/xa-interleaver"
psxavenc_bin="$bin_root/psxavenc"
interleaver_bin="$bin_root/xa-interleaver"

require_tool() {
    local name="$1"
    if ! command -v "$name" >/dev/null 2>&1; then
        echo "missing required XA tool dependency: $name" >&2
        exit 1
    fi
}

require_pkg() {
    local name="$1"
    if ! pkg-config --exists "$name"; then
        echo "missing required XA build dependency: $name" >&2
        echo "install FFmpeg development packages and rerun this script" >&2
        exit 1
    fi
}

clone_or_update() {
    local url="$1"
    local ref="$2"
    local dir="$3"

    if [ ! -d "$dir/.git" ]; then
        rm -rf "$dir"
        git clone "$url" "$dir"
    fi
    git -C "$dir" fetch --quiet origin "$ref"
    git -C "$dir" checkout --quiet "$ref"
}

require_tool git
require_tool g++
require_tool meson
require_tool ninja
require_tool pkg-config
require_pkg libavformat
require_pkg libavcodec
require_pkg libavutil
require_pkg libswresample
require_pkg libswscale

mkdir -p "$src_root" "$bin_root"

if [ ! -x "$psxavenc_bin" ] || [ "${PSPSPS_REBUILD_XA_TOOLS:-0}" = "1" ]; then
    clone_or_update "https://github.com/WonderfulToolchain/psxavenc.git" "$psxavenc_ref" "$psxavenc_src"
    rm -rf "$psxavenc_src/build"
    meson setup "$psxavenc_src/build" "$psxavenc_src" --prefix "$bin_root/psxavenc-install"
    meson compile -C "$psxavenc_src/build"
    cp "$psxavenc_src/build/psxavenc" "$psxavenc_bin"
fi

if [ ! -x "$interleaver_bin" ] || [ "${PSPSPS_REBUILD_XA_TOOLS:-0}" = "1" ]; then
    clone_or_update "https://github.com/N4gtan/xa-interleaver.git" "$interleaver_ref" "$interleaver_src"
    g++ -std=c++17 -O2 -o "$interleaver_bin" "$interleaver_src/xa-interleaver.cxx"
fi

test -x "$psxavenc_bin"
test -x "$interleaver_bin"
printf "XA tools ready: %s %s\n" "$psxavenc_bin" "$interleaver_bin"
