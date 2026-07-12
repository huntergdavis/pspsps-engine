#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/.."
repo_root="$PWD"

source_dir="${ZOOMIES_XA_SOURCE_DIR:-scratch/zoomies_music_work/remapped_inverse_fidelity_audition_16bit}"
source_hashes="config/ps1/zoomies_xa_sources.sha256"
out_dir="${ZOOMIES_XA_OUT_DIR:-build-assets/music/xa}"
loop_seconds="${ZOOMIES_XA_LOOP_SECONDS:-168}"
file_number="${ZOOMIES_XA_FILE_NUMBER:-1}"
stride="${ZOOMIES_XA_STRIDE:-4}"
sample_rate="${ZOOMIES_XA_SAMPLE_RATE:-37800}"

require_tool() {
    local name="$1"
    if ! command -v "$name" >/dev/null 2>&1; then
        echo "missing required tool: $name" >&2
        exit 1
    fi
}

require_tool ffmpeg
require_tool ffprobe
require_tool sha256sum
require_tool wc

if [ ! -d "$source_dir" ]; then
    echo "missing Zoomies XA source directory: $source_dir" >&2
    echo "set ZOOMIES_XA_SOURCE_DIR to the remapped 16-bit WAV folder" >&2
    exit 1
fi

(cd "$source_dir" && sha256sum --check "$repo_root/$source_hashes")

./scripts/ensure-xa-tools.sh

psxavenc="${PSPSPS_XA_TOOL_BIN_DIR:-scratch/tools}/psxavenc"
interleaver="${PSPSPS_XA_TOOL_BIN_DIR:-scratch/tools}/xa-interleaver"

mkdir -p "$out_dir"
tmp_dir="$out_dir/.tmp"
rm -rf "$tmp_dir"
mkdir -p "$tmp_dir"

tracks=(
    "0|4|full_color_no_hiss|Solace|gfx_level_4_full_color_no_hiss__solace.wav"
    "1|3|blocky_pixels_light_hiss|Porcupine Rag|gfx_level_3_blocky_pixels_light_hiss__porcupine_rag.wav"
    "2|2|color_text_more_hiss|Black and White Rag|gfx_level_2_color_text_more_hiss__black_and_white_rag.wav"
    "3|1|bw_text_most_hiss|Kitten on the Keys|gfx_level_1_bw_text_most_hiss__kitten_on_the_keys.wav"
)

manifest_csv="$tmp_dir/zoomies_xa_interleave.csv"
manifest_tsv="$out_dir/MANIFEST.tsv"
: > "$manifest_csv"
printf "xa_file\txa_channel\tgraphics_level\tslug\ttitle\tloop_seconds\tsample_rate\tinterleave_stride\txa_bytes\txa_sha256\tfile\n" > "$manifest_tsv"

for spec in "${tracks[@]}"; do
    IFS='|' read -r channel gfx slug title source_name <<< "$spec"
    source_path="$source_dir/$source_name"
    wav_path="$tmp_dir/gfx${gfx}_${slug}_${sample_rate}.wav"
    xa_name="GFX${gfx}_${slug}.xa"
    xa_path="$tmp_dir/$xa_name"

    if [ ! -f "$source_path" ]; then
        echo "missing Zoomies source WAV: $source_path" >&2
        exit 1
    fi

    ffmpeg -hide_banner -loglevel error -y \
        -stream_loop -1 \
        -i "$source_path" \
        -t "$loop_seconds" \
        -map_metadata -1 \
        -vn \
        -ac 2 \
        -ar "$sample_rate" \
        -sample_fmt s16 \
        "$wav_path"

    "$psxavenc" -q \
        -t xa \
        -f "$sample_rate" \
        -b 4 \
        -c 2 \
        -F "$file_number" \
        -C "$channel" \
        "$wav_path" \
        "$xa_path"

    if [ $(( $(wc -c < "$xa_path") % 2336 )) -ne 0 ]; then
        echo "XA stream is not 2336-byte sector aligned: $xa_path" >&2
        exit 1
    fi

    printf "1,xa,%s,20,%s,%s\n" "$xa_name" "$file_number" "$channel" >> "$manifest_csv"
    xa_bytes="$(wc -c < "$xa_path")"
    xa_sha="$(sha256sum "$xa_path" | awk '{ print $1 }')"
    printf "%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n" \
        "$file_number" "$channel" "$gfx" "$slug" "$title" "$loop_seconds" \
        "$sample_rate" "$stride" "$xa_bytes" "$xa_sha" "$xa_name" >> "$manifest_tsv"
done

(cd "$tmp_dir" && "$repo_root/$interleaver" "$(basename "$manifest_csv")" "$stride" 2336 ZOOMIES.XA)

mv "$tmp_dir/ZOOMIES.XA" "$out_dir/ZOOMIES.XA"
xa_bytes="$(wc -c < "$out_dir/ZOOMIES.XA")"
xa_sha="$(sha256sum "$out_dir/ZOOMIES.XA" | awk '{ print $1 }')"
printf "mixed\tmixed\tmixed\tinterleaved\tZOOMIES.XA\t%s\t%s\t%s\t%s\t%s\tZOOMIES.XA\n" \
    "$loop_seconds" "$sample_rate" "$stride" "$xa_bytes" "$xa_sha" >> "$manifest_tsv"

rm -rf "$tmp_dir"

ls -lh "$out_dir/ZOOMIES.XA" "$manifest_tsv"
