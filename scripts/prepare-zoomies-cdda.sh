#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/.."

source_dir="${ZOOMIES_CDDA_SOURCE_DIR:-scratch/zoomies_music_work/remapped_inverse_fidelity_audition_16bit}"
out_dir="${ZOOMIES_CDDA_OUT_DIR:-build-assets/music/cdda}"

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

if [ ! -d "$source_dir" ]; then
    echo "missing Zoomies CDDA source directory: $source_dir" >&2
    echo "set ZOOMIES_CDDA_SOURCE_DIR to the remapped 16-bit WAV folder" >&2
    exit 1
fi

mkdir -p "$out_dir"
tmp_dir="$out_dir/.tmp"
rm -rf "$tmp_dir"
mkdir -p "$tmp_dir"

tracks=(
    "02|4|full_color_no_hiss|Solace|gfx_level_4_full_color_no_hiss__solace.wav"
    "03|3|blocky_pixels_light_hiss|Porcupine Rag|gfx_level_3_blocky_pixels_light_hiss__porcupine_rag.wav"
    "04|2|color_text_more_hiss|Black and White Rag|gfx_level_2_color_text_more_hiss__black_and_white_rag.wav"
    "05|1|bw_text_most_hiss|Kitten on the Keys|gfx_level_1_bw_text_most_hiss__kitten_on_the_keys.wav"
)

manifest="$out_dir/MANIFEST.tsv"
printf "disc_track\tgraphics_level\tslug\ttitle\tduration_seconds\tbytes\tsha256\tfile\n" > "$manifest"

for spec in "${tracks[@]}"; do
    IFS='|' read -r track gfx slug title source_name <<< "$spec"
    source_path="$source_dir/$source_name"
    dest_name="TRACK${track}_GFX${gfx}_${slug}.wav"
    dest_path="$out_dir/$dest_name"
    tmp_path="$tmp_dir/$dest_name"

    if [ ! -f "$source_path" ]; then
        echo "missing Zoomies source WAV: $source_path" >&2
        exit 1
    fi

    ffmpeg -hide_banner -loglevel error -y \
        -i "$source_path" \
        -map_metadata -1 \
        -vn \
        -ac 2 \
        -ar 44100 \
        -sample_fmt s16 \
        "$tmp_path"

    codec_info="$(ffprobe -v error -select_streams a:0 \
        -show_entries stream=codec_name,sample_rate,channels,bits_per_sample \
        -of compact=p=0:nk=1 "$tmp_path")"
    if [ "$codec_info" != "pcm_s16le|44100|2|16" ]; then
        echo "unexpected CDDA WAV format for $dest_name: $codec_info" >&2
        exit 1
    fi

    mv "$tmp_path" "$dest_path"

    duration="$(ffprobe -v error -select_streams a:0 \
        -show_entries format=duration -of default=nw=1:nk=1 "$dest_path")"
    bytes="$(wc -c < "$dest_path")"
    sha="$(sha256sum "$dest_path" | awk '{ print $1 }')"
    printf "%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n" \
        "$track" "$gfx" "$slug" "$title" "$duration" "$bytes" "$sha" "$dest_name" >> "$manifest"
done

rm -rf "$tmp_dir"

ls -lh "$out_dir"/TRACK*.wav "$manifest"
