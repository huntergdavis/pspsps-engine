#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/.."
repo_root="$PWD"

mode="${1:---check}"
case "$mode" in
    --check|--write) ;;
    *) echo "usage: $0 [--check|--write]" >&2; exit 2 ;;
esac

source_dir="research/audio/sfx/sources"
master_dir="assets/raw/audio/sfx/mastered"
encoded_dir="assets/raw/audio/sfx/encoded"
master_report="assets/raw/audio/sfx/MASTERING.tsv"
source_hashes="config/ps1/zoomies_sfx_sources.sha256"
master_hashes="config/ps1/zoomies_sfx_masters.sha256"
toolchain="config/ps1/zoomies_audio_toolchain.txt"
resident_spec="assets/raw/audio/resident_sfx.json"
psxavenc="${PSPSPS_XA_TOOL_BIN_DIR:-scratch/tools}/psxavenc"

for tool in ffmpeg python3 sha256sum; do
    command -v "$tool" >/dev/null 2>&1 || {
        echo "missing required tool: $tool" >&2
        exit 1
    }
done
[[ -x "$psxavenc" ]] || {
    echo "missing pinned psxavenc: $psxavenc" >&2
    echo "run scripts/ensure-xa-tools.sh first" >&2
    exit 1
}

expected_ffmpeg_sha="$(sed -n 's/^ffmpeg_sha256=//p' "$toolchain")"
expected_psxavenc_sha="$(sed -n 's/^psxavenc_sha256=//p' "$toolchain")"
actual_ffmpeg_sha="$(sha256sum "$(command -v ffmpeg)" | awk '{print $1}')"
actual_psxavenc_sha="$(sha256sum "$psxavenc" | awk '{print $1}')"
[[ "$actual_ffmpeg_sha" = "$expected_ffmpeg_sha" ]] || {
    echo "ffmpeg differs from $toolchain" >&2
    exit 1
}
[[ "$actual_psxavenc_sha" = "$expected_psxavenc_sha" ]] || {
    echo "psxavenc differs from $toolchain" >&2
    exit 1
}

(cd "$source_dir" && sha256sum --check "$repo_root/$source_hashes")
(cd "$master_dir" && sha256sum --check "$repo_root/$master_hashes")

python3 - "$master_dir" "$master_report" "$mode" <<'PY'
import array
import hashlib
import math
from pathlib import Path
import sys
import wave

root = Path(sys.argv[1])
report_path = Path(sys.argv[2])
mode = sys.argv[3]
expected_rates = {
    "good_boy_1950s": 22050,
    "good_boy_1980s": 22050,
    "good_boy_2000s": 22050,
    "good_boy_modern": 32000,
    "oops_1950s": 22050,
    "oops_1980s": 22050,
    "oops_2000s": 22050,
    "oops_modern": 32000,
}
report_rows = [
    "id\tsample_rate\tsample_frames\tduration_seconds\tpeak_dbfs\trms_dbfs\t"
    "onset_ms\tmax_20ms_dbfs\tdc_offset\tmaster_sha256"
]
for name, rate in expected_rates.items():
    path = root / f"{name}.wav"
    with wave.open(str(path), "rb") as wav:
        if (wav.getnchannels(), wav.getsampwidth(), wav.getframerate()) != (1, 2, rate):
            raise SystemExit(f"unexpected mono PCM format: {path}")
        frames = wav.getnframes()
        samples = array.array("h", wav.readframes(frames))
    duration = frames / rate
    normalized = [value / 32768.0 for value in samples]
    peak = max(abs(value) for value in normalized)
    rms = math.sqrt(sum(value * value for value in normalized) / len(normalized))
    peak_db = 20.0 * math.log10(peak)
    rms_db = 20.0 * math.log10(rms)
    onset_threshold = 10.0 ** (-40.0 / 20.0)
    onset_frame = next(
        (index for index, value in enumerate(normalized) if abs(value) >= onset_threshold),
        frames,
    )
    onset_ms = 1000.0 * onset_frame / rate
    window_frames = max(1, rate // 50)
    squares = [value * value for value in normalized]
    window_sum = sum(squares[:window_frames])
    max_window_sum = window_sum
    for index in range(window_frames, len(squares)):
        window_sum += squares[index] - squares[index - window_frames]
        max_window_sum = max(max_window_sum, window_sum)
    max_20ms_rms = math.sqrt(max_window_sum / window_frames)
    max_20ms_db = 20.0 * math.log10(max_20ms_rms)
    dc_offset = abs(sum(normalized) / len(normalized))

    if not 0.35 <= duration <= 0.65:
        raise SystemExit(f"event duration outside contract: {path}: {duration:.6f}s")
    if not -6.0 <= peak_db <= -0.75:
        raise SystemExit(f"event peak outside contract: {path}: {peak_db:.2f} dBFS")
    if not -21.0 <= rms_db <= -10.0:
        raise SystemExit(f"event RMS outside review band: {path}: {rms_db:.2f} dBFS")
    if onset_ms > 8.0:
        raise SystemExit(f"event onset is late: {path}: {onset_ms:.2f} ms")
    if not -10.0 <= max_20ms_db <= -8.5:
        raise SystemExit(
            f"event 20 ms attack outside contract: {path}: {max_20ms_db:.2f} dBFS"
        )
    if dc_offset >= 0.001:
        raise SystemExit(f"event DC offset outside contract: {path}: {dc_offset:.6f}")
    report_rows.append(
        f"{name}\t{rate}\t{frames}\t{duration:.6f}\t{peak_db:.2f}\t{rms_db:.2f}\t"
        f"{onset_ms:.2f}\t{max_20ms_db:.2f}\t{dc_offset:.6f}\t"
        f"{hashlib.sha256(path.read_bytes()).hexdigest()}"
    )

report = "\n".join(report_rows) + "\n"
if mode == "--write":
    report_path.write_text(report, encoding="ascii")
elif report_path.read_text(encoding="ascii") != report:
    raise SystemExit(f"mastering report is stale: {report_path}")
PY

tmp_dir="$(mktemp -d)"
trap 'rm -rf "$tmp_dir"' EXIT

while IFS='|' read -r id rate; do
    "$psxavenc" -q -t spu -f "$rate" -a 64 -n \
        "$master_dir/$id.wav" "$tmp_dir/$id.spu"
done <<'EOF'
oops_1950s|22050
oops_1980s|22050
oops_2000s|22050
oops_modern|32000
good_boy_1950s|22050
good_boy_1980s|22050
good_boy_2000s|22050
good_boy_modern|32000
EOF

# Phase-one action slots remain intentionally tiny until their own reviewed
# sounds land. They are valid one-block tones, not malformed fake ADPCM.
while IFS='|' read -r id rate frequency; do
    ffmpeg -hide_banner -loglevel error -y -f lavfi \
        -i "sine=frequency=${frequency}:sample_rate=${rate}:duration=0.001" \
        -map_metadata -1 -ac 1 -ar "$rate" -sample_fmt s16 "$tmp_dir/$id.wav"
    "$psxavenc" -q -t spu -f "$rate" -a 64 -n \
        "$tmp_dir/$id.wav" "$tmp_dir/$id.spu"
done <<'EOF'
ui_move|14000|920
ui_confirm|16000|1180
ui_back|9000|520
jump|15000|1340
pickup|12000|1560
stomp|8000|340
respawn|7000|440
goal|18000|1760
EOF

python3 - "$tmp_dir" <<'PY'
import math
from pathlib import Path
import sys

root = Path(sys.argv[1])
event_rates = {
    "good_boy_1950s": 22050,
    "good_boy_1980s": 22050,
    "good_boy_2000s": 22050,
    "good_boy_modern": 32000,
    "oops_1950s": 22050,
    "oops_1980s": 22050,
    "oops_2000s": 22050,
    "oops_modern": 32000,
}
predictors = ((0, 0), (60, 0), (115, -52), (98, -55), (122, -60))


def decode_spu(data, terminal_offset):
    decoded = []
    previous_1 = 0
    previous_2 = 0
    for offset in range(0, terminal_offset, 16):
        block = data[offset:offset + 16]
        shift = block[0] & 0x0f
        predictor = block[0] >> 4
        if predictor >= len(predictors):
            raise SystemExit(f"invalid SPU predictor at byte {offset}: {predictor}")
        coefficient_1, coefficient_2 = predictors[predictor]
        for byte in block[2:]:
            for nibble in (byte & 0x0f, byte >> 4):
                if nibble >= 8:
                    nibble -= 16
                sample = (nibble << 12) >> shift
                sample += (
                    previous_1 * coefficient_1 + previous_2 * coefficient_2 + 32
                ) >> 6
                sample = max(-32768, min(32767, sample))
                decoded.append(sample)
                previous_2, previous_1 = previous_1, sample
    return decoded


total = 0
for path in sorted(root.glob("*.spu")):
    data = path.read_bytes()
    total += len(data)
    if not data or len(data) % 64:
        raise SystemExit(f"invalid resident alignment: {path}: {len(data)}")
    if data[:16] != bytes(16):
        raise SystemExit(f"missing decoder reset block: {path}")
    traps = []
    for offset in range(16, len(data), 16):
        block = data[offset:offset + 16]
        if block[1] == 0x05:
            traps.append(offset)
    if len(traps) != 1:
        raise SystemExit(f"expected one terminal trap: {path}: {traps}")
    trap = traps[0]
    if data[trap:trap + 16] != bytes((0, 5)) + bytes(14):
        raise SystemExit(f"malformed terminal trap: {path}")
    if any(data[trap + 16:]):
        raise SystemExit(f"nonzero padding after terminal trap: {path}")
    if path.stem in event_rates:
        rate = event_rates[path.stem]
        decoded = decode_spu(data, trap)
        peak = max(abs(sample) for sample in decoded) / 32768.0
        peak_db = 20.0 * math.log10(peak)
        onset_sample = next(
            (index for index, sample in enumerate(decoded) if abs(sample) >= 328),
            len(decoded),
        )
        onset_ms = 1000.0 * onset_sample / rate
        window_samples = max(1, rate // 50)
        squares = [(sample / 32768.0) ** 2 for sample in decoded]
        window_sum = sum(squares[:window_samples])
        max_window_sum = window_sum
        for index in range(window_samples, len(squares)):
            window_sum += squares[index] - squares[index - window_samples]
            max_window_sum = max(max_window_sum, window_sum)
        max_20ms_db = 20.0 * math.log10(
            math.sqrt(max_window_sum / window_samples)
        )
        if onset_ms > 10.0:
            raise SystemExit(f"encoded event onset is late: {path}: {onset_ms:.2f} ms")
        if not -6.5 <= peak_db <= -0.5:
            raise SystemExit(f"encoded event peak outside contract: {path}: {peak_db:.2f} dBFS")
        if not -10.2 <= max_20ms_db <= -8.3:
            raise SystemExit(
                f"encoded event 20 ms attack outside contract: {path}: "
                f"{max_20ms_db:.2f} dBFS"
            )
if total > 64 * 1024:
    raise SystemExit(f"resident SFX bank exceeds 64 KiB: {total}")
print(f"validated 16 resident SPU samples ({total} bytes)")
PY

mkdir -p "$encoded_dir"
if [[ "$mode" = "--write" ]]; then
    install -m 0644 "$tmp_dir"/*.spu "$encoded_dir"/
else
    for generated in "$tmp_dir"/*.spu; do
        checked="$encoded_dir/$(basename "$generated")"
        cmp "$generated" "$checked" || {
            echo "encoded SFX is stale: $checked" >&2
            exit 1
        }
    done
fi

python3 - "$resident_spec" "$mode" <<'PY'
import hashlib
import json
from pathlib import Path
import sys

spec_path = Path(sys.argv[1])
mode = sys.argv[2]
payload = json.loads(spec_path.read_text(encoding="utf-8"))
changed = False
for sample in payload["samples"]:
    encoded = spec_path.parent / sample["encoded_file"]
    digest = hashlib.sha256(encoded.read_bytes()).hexdigest()
    if sample.get("sha256") != digest:
        if mode != "--write":
            raise SystemExit(f"resident SFX hash is stale: {sample['id']}")
        sample["sha256"] = digest
        changed = True
if changed:
    spec_path.write_text(json.dumps(payload, indent=2) + "\n", encoding="utf-8")
PY

echo "Zoomies event SFX $mode passed"
