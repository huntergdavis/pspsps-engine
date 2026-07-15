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
source_hashes="config/ps1/zoomies_sfx_sources.sha256"
master_hashes="config/ps1/zoomies_sfx_masters.sha256"
toolchain="config/ps1/zoomies_audio_toolchain.txt"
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

python3 - "$master_dir" <<'PY'
import array
import math
from pathlib import Path
import sys
import wave

root = Path(sys.argv[1])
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
for name, rate in expected_rates.items():
    path = root / f"{name}.wav"
    with wave.open(str(path), "rb") as wav:
        if (wav.getnchannels(), wav.getsampwidth(), wav.getframerate()) != (1, 2, rate):
            raise SystemExit(f"unexpected mono PCM format: {path}")
        frames = wav.getnframes()
        samples = array.array("h", wav.readframes(frames))
    duration = frames / rate
    peak = max(abs(value) for value in samples) / 32768.0
    rms = math.sqrt(sum(value * value for value in samples) / len(samples)) / 32768.0
    peak_db = 20.0 * math.log10(peak)
    rms_db = 20.0 * math.log10(rms)
    if not 0.25 <= duration <= 0.80:
        raise SystemExit(f"event duration outside contract: {path}: {duration:.6f}s")
    if peak_db > -2.8:
        raise SystemExit(f"event exceeds peak ceiling: {path}: {peak_db:.2f} dBFS")
    if not -23.0 <= rms_db <= -12.0:
        raise SystemExit(f"event RMS outside review band: {path}: {rms_db:.2f} dBFS")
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
from pathlib import Path
import sys

root = Path(sys.argv[1])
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

echo "Zoomies event SFX $mode passed"
