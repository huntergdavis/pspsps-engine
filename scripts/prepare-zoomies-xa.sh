#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/.."
repo_root="$PWD"

source_dir="${ZOOMIES_XA_SOURCE_DIR:-build-assets/music/masters}"
source_hashes="config/ps1/zoomies_xa_sources.sha256"
out_dir="${ZOOMIES_XA_OUT_DIR:-build-assets/music/xa}"
loop_seconds="${ZOOMIES_XA_LOOP_SECONDS:-256}"
file_number="${ZOOMIES_XA_FILE_NUMBER:-1}"
stride="${ZOOMIES_XA_STRIDE:-4}"
sample_rate="${ZOOMIES_XA_SAMPLE_RATE:-37800}"
bits_per_sample="${ZOOMIES_XA_BITS_PER_SAMPLE:-8}"
audio_channels=2
disc_speed=2
frames_per_sector=1008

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

if [ -z "${ZOOMIES_XA_SOURCE_DIR:-}" ]; then
    ZOOMIES_MASTER_SECONDS="$loop_seconds" \
        ZOOMIES_MASTER_OUT_DIR="$source_dir" \
        ./scripts/prepare-zoomies-masters.sh
fi
if [ ! -d "$source_dir" ]; then
    echo "missing Zoomies XA source directory: $source_dir" >&2
    echo "set ZOOMIES_XA_SOURCE_DIR to the mastered 16-bit WAV folder" >&2
    exit 1
fi

if [ "$sample_rate" -ne 37800 ] || [ "$bits_per_sample" -ne 8 ] \
    || [ "$stride" -ne 4 ] || [ "$audio_channels" -ne 2 ]; then
    echo "Zoomies requires 37800 Hz stereo 8-bit XA at stride 4" >&2
    exit 1
fi
if [ $((sample_rate * stride)) -ne $((75 * disc_speed * frames_per_sector)) ]; then
    echo "XA cadence mismatch between encoded audio and ${disc_speed}x disc delivery" >&2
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
    "0|4|modern|Jump, Slide, Race!|gfx_level_4_modern__jump_slide_race.wav"
    "1|3|early_2000s|Shiny Tech|gfx_level_3_2000s__shiny_tech.wav"
    "2|2|1980s|Cyber Runner|gfx_level_2_1980s__cyber_runner.wav"
    "3|1|1950s|Malt Shop Bop|gfx_level_1_1950s__malt_shop_bop.wav"
)

manifest_csv="$tmp_dir/zoomies_xa_interleave.csv"
manifest_tsv="$out_dir/MANIFEST.tsv"
: > "$manifest_csv"
printf "xa_file\txa_channel\tgraphics_level\tslug\ttitle\tloop_seconds\tsample_rate\txa_bits\tframes_per_sector\tdisc_speed\tinterleave_stride\tmaster_sha256\txa_bytes\txa_sha256\tfile\n" > "$manifest_tsv"

for spec in "${tracks[@]}"; do
    IFS='|' read -r channel gfx slug title source_name <<< "$spec"
    source_path="$source_dir/$source_name"
    xa_name="GFX${gfx}_${slug}.xa"
    xa_path="$tmp_dir/$xa_name"

    if [ ! -f "$source_path" ]; then
        echo "missing Zoomies source WAV: $source_path" >&2
        exit 1
    fi

    codec_info="$(ffprobe -v error -select_streams a:0 \
        -show_entries stream=codec_name,sample_rate,channels,bits_per_sample,duration_ts \
        -of compact=p=0:nk=1 "$source_path")"
    expected_frames=$((loop_seconds * sample_rate))
    if [ "$codec_info" != "pcm_s16le|${sample_rate}|${audio_channels}|16|${expected_frames}" ]; then
        echo "unexpected mastered PCM contract for $source_path: $codec_info" >&2
        exit 1
    fi

    "$psxavenc" -q \
        -t xa \
        -f "$sample_rate" \
        -b "$bits_per_sample" \
        -c "$audio_channels" \
        -F "$file_number" \
        -C "$channel" \
        "$source_path" \
        "$xa_path"

    # psxavenc marks the terminal sector EOF after calculating its EDC.
    # Finalize that integrity word before hashing and interleaving.
    ./scripts/zoomies_xa_edc.py --rewrite "$xa_path"

    if [ $(( $(wc -c < "$xa_path") % 2336 )) -ne 0 ]; then
        echo "XA stream is not 2336-byte sector aligned: $xa_path" >&2
        exit 1
    fi

    printf "1,xa,%s,20,%s,%s,0x%02x%02x0000\n" \
        "$xa_name" "$file_number" "$channel" "$file_number" "$channel" \
        >> "$manifest_csv"
    xa_bytes="$(wc -c < "$xa_path")"
    xa_sha="$(sha256sum "$xa_path" | awk '{ print $1 }')"
    master_sha="$(sha256sum "$source_path" | awk '{ print $1 }')"
    printf "%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n" \
        "$file_number" "$channel" "$gfx" "$slug" "$title" "$loop_seconds" \
        "$sample_rate" "$bits_per_sample" "$frames_per_sector" "$disc_speed" \
        "$stride" "$master_sha" "$xa_bytes" "$xa_sha" "$xa_name" >> "$manifest_tsv"
done

(cd "$tmp_dir" && "$repo_root/$interleaver" "$(basename "$manifest_csv")" "$stride" 2336 ZOOMIES.XA)

./scripts/zoomies_xa_edc.py "$tmp_dir/ZOOMIES.XA"

mv "$tmp_dir/ZOOMIES.XA" "$out_dir/ZOOMIES.XA"
xa_bytes="$(wc -c < "$out_dir/ZOOMIES.XA")"
xa_sha="$(sha256sum "$out_dir/ZOOMIES.XA" | awk '{ print $1 }')"
printf "mixed\tmixed\tmixed\tinterleaved\tZOOMIES.XA\t%s\t%s\t%s\t%s\t%s\t%s\tmixed\t%s\t%s\tZOOMIES.XA\n" \
    "$loop_seconds" "$sample_rate" "$bits_per_sample" "$frames_per_sector" \
    "$disc_speed" "$stride" "$xa_bytes" "$xa_sha" >> "$manifest_tsv"

rm -rf "$tmp_dir"

./scripts/validate-zoomies-xa.py \
    --xa "$out_dir/ZOOMIES.XA" \
    --manifest "$manifest_tsv" \
    --masters "$source_dir" \
    --vgmstream-cli "${PSPSPS_XA_TOOL_BIN_DIR:-scratch/tools}/vgmstream-cli" \
    --ffmpeg "$(command -v ffmpeg)"

ls -lh "$out_dir/ZOOMIES.XA" "$manifest_tsv"
