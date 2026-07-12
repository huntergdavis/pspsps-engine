#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/.."
repo_root="$PWD"

source_dir="${ZOOMIES_SOUNDTRACK_SOURCE_DIR:-research/audio/decade_soundtrack/sources}"
source_hashes="config/ps1/zoomies_soundtrack_sources.sha256"
toolchain_contract="config/ps1/zoomies_audio_toolchain.txt"
out_dir="${ZOOMIES_MASTER_OUT_DIR:-build-assets/music/masters}"
master_seconds="${ZOOMIES_MASTER_SECONDS:-256}"
work_rate=48000
sample_rate="${ZOOMIES_XA_SAMPLE_RATE:-37800}"
target_lufs="${ZOOMIES_MASTER_TARGET_LUFS:--19.0}"
peak_ceiling="${ZOOMIES_MASTER_TRUE_PEAK_DBTP:--1.5}"
crossfade_frames=2400
boundary_fade_frames=2400

require_tool() {
    command -v "$1" >/dev/null 2>&1 || {
        echo "missing required tool: $1" >&2
        exit 1
    }
}

require_tool ffmpeg
require_tool ffprobe
require_tool python3
require_tool sha256sum

expected_ffmpeg_version="$(sed -n 's/^ffmpeg_version=//p' "$toolchain_contract")"
expected_ffmpeg_sha="$(sed -n 's/^ffmpeg_sha256=//p' "$toolchain_contract")"
expected_ffprobe_sha="$(sed -n 's/^ffprobe_sha256=//p' "$toolchain_contract")"
actual_ffmpeg_version="$(ffmpeg -version | sed -n '1p')"
actual_ffmpeg_sha="$(sha256sum "$(command -v ffmpeg)" | awk '{print $1}')"
actual_ffprobe_sha="$(sha256sum "$(command -v ffprobe)" | awk '{print $1}')"
if [[ "$actual_ffmpeg_version" != "$expected_ffmpeg_version" \
    || "$actual_ffmpeg_sha" != "$expected_ffmpeg_sha" \
    || "$actual_ffprobe_sha" != "$expected_ffprobe_sha" ]]; then
    echo "Zoomies audio toolchain differs from $toolchain_contract" >&2
    exit 1
fi

[[ "$master_seconds" =~ ^[1-9][0-9]*$ ]] || {
    echo "ZOOMIES_MASTER_SECONDS must be a positive integer" >&2
    exit 1
}
[[ "$sample_rate" = "37800" ]] || {
    echo "Zoomies XA masters require a 37800 Hz sample rate" >&2
    exit 1
}
[[ -d "$source_dir" ]] || {
    echo "missing soundtrack source directory: $source_dir" >&2
    exit 1
}
(cd "$source_dir" && sha256sum --check "$repo_root/$source_hashes")

mkdir -p "$out_dir"
tmp_dir="$out_dir/.tmp"
rm -rf "$tmp_dir"
mkdir -p "$tmp_dir" "$out_dir/qa"
trap 'rm -rf "$tmp_dir"' EXIT

target_work_frames=$((master_seconds * work_rate))
target_frames=$((master_seconds * sample_rate))
manifest="$out_dir/MASTERING.tsv"
cat > "$out_dir/TOOLCHAIN.txt" <<EOF
$actual_ffmpeg_version
ffmpeg_sha256=$actual_ffmpeg_sha
ffprobe_sha256=$actual_ffprobe_sha
EOF
printf 'graphics_level\ttitle\tartist\tauthoring\tsource_file\tsource_sha256\tsource_seconds\tloop_start_seconds\tloop_unit_seconds\tstatic_gain_db\tmaster_lufs\tmaster_true_peak_dbtp\tmaster_lra_lu\tsample_rate\tsample_frames\tmaster_sha256\tfile\n' > "$manifest"

probe_frames() {
    ffprobe -v error -select_streams a:0 -show_entries stream=duration_ts \
        -of default=nw=1:nk=1 "$1"
}

probe_seconds() {
    ffprobe -v error -show_entries format=duration -of default=nw=1:nk=1 "$1"
}

measure_loudness() {
    local input="$1"
    local log="$2"
    ffmpeg -hide_banner -nostdin -nostats -i "$input" \
        -map_metadata -1 -vn -af 'ebur128=peak=true' \
        -f null - >/dev/null 2> "$log"
    python3 - "$log" <<'PY'
import re
import sys

text = open(sys.argv[1], encoding="utf-8").read()
if "Summary:" not in text:
    raise SystemExit("ffmpeg did not emit an EBU R128 summary")
summary = text.rsplit("Summary:", 1)[1]
patterns = (
    r"Integrated loudness:\s*I:\s*([-+0-9.]+)",
    r"True peak:\s*Peak:\s*([-+0-9.]+)",
    r"Loudness range:\s*LRA:\s*([-+0-9.]+)",
    r"Integrated loudness:.*?Threshold:\s*([-+0-9.]+)",
)
values = []
for pattern in patterns:
    match = re.search(pattern, summary, re.DOTALL)
    if match is None:
        raise SystemExit(f"missing EBU R128 field: {pattern}")
    values.append(match.group(1))
print(*values, sep="\t")
PY
}

decode_program() {
    local source="$1"
    local output="$2"
    ffmpeg -hide_banner -nostdin -loglevel error -y \
        -i "$source" -map 0:a:0 -map_metadata -1 -vn \
        -af "aresample=${work_rate}:resampler=soxr:precision=28,aformat=sample_fmts=flt:channel_layouts=stereo" \
        -ac 2 -ar "$work_rate" -c:a pcm_f32le "$output"
}

make_loop_bed() {
    local program="$1"
    local start_seconds="$2"
    local unit_seconds="$3"
    local needed_frames="$4"
    local output="$5"
    local unit="$tmp_dir/loop-unit.wav"
    local start_frame unit_frames repeats filter previous current i

    read -r start_frame unit_frames repeats < <(python3 - \
        "$start_seconds" "$unit_seconds" "$work_rate" "$needed_frames" "$crossfade_frames" <<'PY'
import math
import sys

start, length = map(float, sys.argv[1:3])
rate, needed, crossfade = map(int, sys.argv[3:])
start_frames = round(start * rate)
unit_frames = round(length * rate)
if unit_frames <= crossfade:
    raise SystemExit("loop unit is shorter than its crossfade")
repeats = max(2, math.ceil((needed - crossfade) / (unit_frames - crossfade)))
print(start_frames, unit_frames, repeats)
PY
    )

    ffmpeg -hide_banner -nostdin -loglevel error -y \
        -i "$program" -map_metadata -1 -vn \
        -af "atrim=start_sample=${start_frame}:end_sample=$((start_frame + unit_frames)),asetpts=PTS-STARTPTS" \
        -ac 2 -ar "$work_rate" -c:a pcm_f32le "$unit"

    local -a inputs=()
    for ((i = 0; i < repeats; i++)); do
        inputs+=(-i "$unit")
    done
    previous="0:a"
    filter=""
    for ((i = 1; i < repeats; i++)); do
        current="x${i}"
        filter+="[${previous}][${i}:a]acrossfade=ns=${crossfade_frames}:c1=tri:c2=tri[${current}];"
        previous="$current"
    done
    filter+="[${previous}]atrim=end_sample=${needed_frames},asetpts=PTS-STARTPTS[bed]"

    ffmpeg -hide_banner -nostdin -loglevel error -y \
        "${inputs[@]}" -filter_complex "$filter" -map '[bed]' \
        -ac 2 -ar "$work_rate" -c:a pcm_f32le "$output"
}

author_complete_plus_loop() {
    local source="$1"
    local loop_start="$2"
    local loop_unit="$3"
    local arranged="$4"
    local program="$tmp_dir/program.wav"
    local bed="$tmp_dir/loop-bed.wav"
    local program_frames bed_frames

    decode_program "$source" "$program"
    program_frames="$(probe_frames "$program")"
    (( program_frames < target_work_frames )) || {
        echo "source does not fit complete in ${master_seconds}s: $source" >&2
        exit 1
    }
    bed_frames=$((target_work_frames - program_frames + crossfade_frames))
    make_loop_bed "$program" "$loop_start" "$loop_unit" "$bed_frames" "$bed"

    ffmpeg -hide_banner -nostdin -loglevel error -y \
        -i "$program" -i "$bed" -filter_complex \
        "[0:a][1:a]acrossfade=ns=${crossfade_frames}:c1=tri:c2=tri,atrim=end_sample=${target_work_frames},asetpts=PTS-STARTPTS,afade=t=in:ss=0:ns=${boundary_fade_frames},afade=t=out:ss=$((target_work_frames - boundary_fade_frames)):ns=${boundary_fade_frames}[arranged]" \
        -map '[arranged]' -ac 2 -ar "$work_rate" -c:a pcm_f32le "$arranged"
}

author_native_loop() {
    local source="$1"
    local arranged="$2"
    local program="$tmp_dir/program.wav"
    local program_frames repeats

    decode_program "$source" "$program"
    program_frames="$(probe_frames "$program")"
    (( target_work_frames % program_frames == 0 )) || {
        echo "native loop does not divide the ${master_seconds}s timeline: $source" >&2
        exit 1
    }
    repeats=$((target_work_frames / program_frames))
    ffmpeg -hide_banner -nostdin -loglevel error -y \
        -stream_loop "$((repeats - 1))" -i "$program" -map_metadata -1 -vn \
        -af "atrim=end_sample=${target_work_frames},asetpts=PTS-STARTPTS" \
        -ac 2 -ar "$work_rate" -c:a pcm_f32le "$arranged"
}

tracks=(
    '1|Malt Shop Bop|Kevin MacLeod|complete-plus-loop|level1_malt_shop_bop.mp3|38.918919|12.972973|gfx_level_1_1950s__malt_shop_bop.wav'
    '2|Cyber Runner|ansimuz|complete-plus-loop|level2_cyber_runner_cc0.wav|16.000000|16.000000|gfx_level_2_1980s__cyber_runner.wav'
    '3|Shiny Tech|Kevin MacLeod|complete-plus-loop|level3_shiny_tech.mp3|55.652174|13.913043|gfx_level_3_2000s__shiny_tech.wav'
    '4|Jump, Slide, Race!|Umplix|native-loop|level4_jump_slide_race_ccby4.wav|0.000000|64.000000|gfx_level_4_modern__jump_slide_race.wav'
)

for spec in "${tracks[@]}"; do
    IFS='|' read -r gfx title artist authoring source_name loop_start loop_unit output_name <<< "$spec"
    source="$source_dir/$source_name"
    arranged="$tmp_dir/gfx${gfx}-arranged.wav"
    master="$out_dir/$output_name"
    pre_log="$tmp_dir/gfx${gfx}-pre.log"
    post_log="$tmp_dir/gfx${gfx}-post.log"

    [[ -s "$source" ]] || { echo "missing approved soundtrack source: $source" >&2; exit 1; }
    if [[ "$authoring" = "native-loop" ]]; then
        author_native_loop "$source" "$arranged"
    else
        author_complete_plus_loop "$source" "$loop_start" "$loop_unit" "$arranged"
    fi
    [[ "$(probe_frames "$arranged")" = "$target_work_frames" ]] || {
        echo "authored timeline has the wrong frame count: $arranged" >&2
        exit 1
    }

    IFS=$'\t' read -r input_lufs input_peak _input_lra _input_threshold < <(
        measure_loudness "$arranged" "$pre_log"
    )
    static_gain="$(python3 - "$target_lufs" "$peak_ceiling" "$input_lufs" "$input_peak" <<'PY'
import sys

target, ceiling, loudness, peak = map(float, sys.argv[1:])
print(f"{min(target - loudness, ceiling - peak):.4f}")
PY
    )"

    ffmpeg -hide_banner -nostdin -loglevel error -y \
        -i "$arranged" -map_metadata -1 -vn \
        -af "volume=${static_gain}dB:precision=double,highpass=f=20,aresample=${sample_rate}:resampler=soxr:precision=28:cutoff=0.95:osf=s16:dither_method=triangular_hp,apad=whole_len=${target_frames},atrim=end_sample=${target_frames}" \
        -ac 2 -ar "$sample_rate" -c:a pcm_s16le "$master"

    codec_info="$(ffprobe -v error -select_streams a:0 \
        -show_entries stream=codec_name,sample_rate,channels,bits_per_sample,duration_ts \
        -of compact=p=0:nk=1 "$master")"
    [[ "$codec_info" = "pcm_s16le|${sample_rate}|2|16|${target_frames}" ]] || {
        echo "unexpected master PCM contract for $master: $codec_info" >&2
        exit 1
    }
    IFS=$'\t' read -r master_lufs master_peak master_lra _master_threshold < <(
        measure_loudness "$master" "$post_log"
    )
    python3 - "$master_lufs" "$master_peak" "$target_lufs" "$peak_ceiling" <<'PY'
import sys

loudness, peak, target, ceiling = map(float, sys.argv[1:])
if abs(loudness - target) > 0.6:
    raise SystemExit(f"master loudness {loudness:.2f} LUFS is outside {target:.2f} +/- 0.6")
if peak > ceiling + 0.15:
    raise SystemExit(f"master true peak {peak:.2f} dBTP exceeds {ceiling:.2f} dBTP")
PY

    ffmpeg -hide_banner -nostdin -loglevel error -y -i "$master" \
        -filter_complex 'showwavespic=s=1600x240:split_channels=1:colors=0x56cfe1|0xffd166' \
        -frames:v 1 "$out_dir/qa/gfx${gfx}_waveform.png"
    ffmpeg -hide_banner -nostdin -loglevel error -y -i "$master" \
        -filter_complex 'showspectrumpic=s=1600x480:legend=1:scale=log:color=viridis' \
        -frames:v 1 "$out_dir/qa/gfx${gfx}_spectrum.png"

    source_sha="$(sha256sum "$source" | awk '{print $1}')"
    source_seconds="$(probe_seconds "$source")"
    master_sha="$(sha256sum "$master" | awk '{print $1}')"
    printf '%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n' \
        "$gfx" "$title" "$artist" "$authoring" "$source_name" "$source_sha" \
        "$source_seconds" "$loop_start" "$loop_unit" "$static_gain" \
        "$master_lufs" "$master_peak" "$master_lra" "$sample_rate" \
        "$target_frames" "$master_sha" "$output_name" >> "$manifest"
done

rm -rf "$tmp_dir"
trap - EXIT
ls -lh "$out_dir"/*.wav "$manifest" "$out_dir"/qa/*.png
