#!/usr/bin/env python3
"""Validate and decode the shipping Zoomies interleaved XA soundtrack."""

from __future__ import annotations

import argparse
import csv
import hashlib
import re
import struct
import subprocess
import tempfile
import wave
from collections import Counter
from fractions import Fraction
from pathlib import Path

from zoomies_xa_edc import scan_form2_edc


SECTOR_BYTES = 2336
RAW_SECTOR_BYTES = 2352
SYNC = b"\x00" + (b"\xff" * 10) + b"\x00"
EXPECTED = (
    (0, 4, "modern", "Jump, Slide, Race!", "gfx_level_4_modern__jump_slide_race.wav"),
    (1, 3, "early_2000s", "Shiny Tech", "gfx_level_3_2000s__shiny_tech.wav"),
    (2, 2, "1980s", "Cyber Runner", "gfx_level_2_1980s__cyber_runner.wav"),
    (3, 1, "1950s", "Malt Shop Bop", "gfx_level_1_1950s__malt_shop_bop.wav"),
)


def fail(message: str) -> None:
    raise SystemExit(f"Zoomies XA validation failed: {message}")


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def bcd(value: int) -> int:
    return ((value // 10) << 4) | (value % 10)


def raw_sector_prefix(lba: int) -> bytes:
    absolute = lba + 150
    minute, remainder = divmod(absolute, 75 * 60)
    second, frame = divmod(remainder, 75)
    return SYNC + bytes((bcd(minute), bcd(second), bcd(frame), 2))


def write_cdxa_wrapper(
    xa_path: Path,
    output_path: Path,
    *,
    channel: int,
    sector_count: int,
) -> None:
    data_size = sector_count * RAW_SECTOR_BYTES
    header = (
        b"RIFF"
        + struct.pack("<I", data_size + 36)
        + b"CDXAfmt "
        + struct.pack("<I", 16)
        + (b"\x00" * 16)
        + b"data"
        + struct.pack("<I", data_size)
    )
    with xa_path.open("rb") as source, output_path.open("wb") as output:
        output.write(header)
        for index in range(sector_count):
            source.seek((index * 4 + channel) * SECTOR_BYTES)
            sector = source.read(SECTOR_BYTES)
            if len(sector) != SECTOR_BYTES:
                fail(f"short sector for channel {channel} at {index}")
            output.write(raw_sector_prefix(index))
            output.write(sector)


def measure_loudness(ffmpeg: Path, wav_path: Path) -> tuple[float, float, float]:
    result = subprocess.run(
        [
            str(ffmpeg),
            "-hide_banner",
            "-nostdin",
            "-nostats",
            "-i",
            str(wav_path),
            "-af",
            "ebur128=peak=true",
            "-f",
            "null",
            "-",
        ],
        check=False,
        stdout=subprocess.DEVNULL,
        stderr=subprocess.PIPE,
        text=True,
    )
    if result.returncode != 0 or "Summary:" not in result.stderr:
        fail(f"FFmpeg could not measure decoded XA: {wav_path}")
    summary = result.stderr.rsplit("Summary:", 1)[1]
    patterns = (
        r"Integrated loudness:\s*I:\s*([-+0-9.]+)",
        r"True peak:\s*Peak:\s*([-+0-9.]+)",
        r"Loudness range:\s*LRA:\s*([-+0-9.]+)",
    )
    values = []
    for pattern in patterns:
        match = re.search(pattern, summary, re.DOTALL)
        if match is None:
            fail(f"missing decoded loudness field: {pattern}")
        values.append(float(match.group(1)))
    return values[0], values[1], values[2]


def boundary_jump(wav_path: Path) -> tuple[int, int]:
    with wave.open(str(wav_path), "rb") as stream:
        stream.setpos(0)
        first = struct.unpack("<hh", stream.readframes(1))
        stream.setpos(stream.getnframes() - 1)
        last = struct.unpack("<hh", stream.readframes(1))
    return max(abs(right - left) for left, right in zip(last, first, strict=True)), max(
        abs(value) for value in (*first, *last)
    )


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--xa", type=Path, default=Path("build-assets/music/xa/ZOOMIES.XA"))
    parser.add_argument(
        "--manifest",
        type=Path,
        default=Path("build-assets/music/xa/MANIFEST.tsv"),
    )
    parser.add_argument(
        "--masters",
        type=Path,
        default=Path("build-assets/music/masters"),
    )
    parser.add_argument("--vgmstream-cli", type=Path, default=Path("scratch/tools/vgmstream-cli"))
    parser.add_argument("--ffmpeg", type=Path, default=Path("/usr/bin/ffmpeg"))
    return parser.parse_args()


def main() -> None:
    args = parse_args()
    for path in (args.xa, args.manifest, args.vgmstream_cli, args.ffmpeg):
        if not path.is_file():
            fail(f"missing required file: {path}")

    with args.manifest.open(encoding="utf-8", newline="") as handle:
        rows = list(csv.DictReader(handle, delimiter="\t"))
    if len(rows) != 5:
        fail(f"manifest has {len(rows)} rows, expected 5")

    audio_rows = rows[:4]
    master_frames = 256 * 37800
    audio_sectors = master_frames // 1008
    if master_frames % 1008:
        fail("master timeline is not XA-sector aligned")
    if Fraction(37800, 1008) != Fraction(75 * 2, 4):
        fail("8-bit XA cadence does not match stride-4 delivery at 2x")

    for row, expected in zip(audio_rows, EXPECTED, strict=True):
        channel, gfx, slug, title, master_name = expected
        wanted = {
            "xa_file": "1",
            "xa_channel": str(channel),
            "graphics_level": str(gfx),
            "slug": slug,
            "title": title,
            "loop_seconds": "256",
            "sample_rate": "37800",
            "xa_bits": "8",
            "frames_per_sector": "1008",
            "disc_speed": "2",
            "interleave_stride": "4",
        }
        for key, value in wanted.items():
            if row.get(key) != value:
                fail(f"channel {channel} {key}={row.get(key)!r}, expected {value!r}")
        master = args.masters / master_name
        if not master.is_file() or sha256_file(master) != row["master_sha256"]:
            fail(f"channel {channel} master hash mismatch: {master}")
        with wave.open(str(master), "rb") as stream:
            contract = (
                stream.getframerate(),
                stream.getnchannels(),
                stream.getsampwidth(),
                stream.getnframes(),
            )
        if contract != (37800, 2, 2, master_frames):
            fail(f"channel {channel} master PCM contract is {contract}")
        if int(row["xa_bytes"]) != audio_sectors * SECTOR_BYTES:
            fail(f"channel {channel} encoded byte count is wrong")

    data = args.xa.read_bytes()
    expected_sectors = (audio_sectors + 20) * 4
    if len(data) != expected_sectors * SECTOR_BYTES:
        fail(f"interleaved XA has {len(data)} bytes, expected {expected_sectors * SECTOR_BYTES}")
    mixed = rows[4]
    if mixed["xa_sha256"] != hashlib.sha256(data).hexdigest():
        fail("mixed XA hash does not match its manifest")

    channel_hashes = [hashlib.sha256() for _ in range(4)]
    header_counts: Counter[tuple[int, int, int, int]] = Counter()
    for index in range(expected_sectors):
        sector = data[index * SECTOR_BYTES : (index + 1) * SECTOR_BYTES]
        if sector[:4] != sector[4:8]:
            fail(f"duplicated XA subheader differs at sector {index}")
        header = tuple(sector[:4])
        header_counts[header] += 1
        if index < audio_sectors * 4:
            channel = index % 4
            terminal = index // 4 == audio_sectors - 1
            expected_header = (1, channel, 0xE4 if terminal else 0x64, 0x11)
            if header != expected_header:
                fail(f"audio sector {index} header={header}, expected={expected_header}")
            channel_hashes[channel].update(sector)
        else:
            tail_index = index - audio_sectors * 4
            expected_header = (1, tail_index % 4, 0x80 if tail_index == 79 else 0, 0)
            if header != expected_header:
                fail(f"sentinel sector {tail_index} header={header}, expected={expected_header}")

    for channel, (row, digest) in enumerate(zip(audio_rows, channel_hashes, strict=True)):
        if digest.hexdigest() != row["xa_sha256"]:
            fail(f"deinterleaved channel {channel} hash mismatch")
    scan_form2_edc(args.xa, rewrite=False)

    decoded_rows = []
    with tempfile.TemporaryDirectory(prefix="zoomies-xa-validate-") as directory:
        temp = Path(directory)
        for channel, _gfx, _slug, title, _master_name in EXPECTED:
            wrapper = temp / f"channel-{channel}.xa"
            decoded = temp / f"channel-{channel}.wav"
            write_cdxa_wrapper(args.xa, wrapper, channel=channel, sector_count=audio_sectors)
            result = subprocess.run(
                [str(args.vgmstream_cli), "-i", "-o", str(decoded), str(wrapper)],
                check=False,
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                text=True,
            )
            if result.returncode != 0 or not decoded.is_file():
                fail(f"vgmstream failed for channel {channel}: {result.stderr.strip()}")
            with wave.open(str(decoded), "rb") as stream:
                contract = (
                    stream.getframerate(),
                    stream.getnchannels(),
                    stream.getsampwidth(),
                    stream.getnframes(),
                )
            if contract != (37800, 2, 2, master_frames):
                fail(f"decoded channel {channel} PCM contract is {contract}")
            loudness, true_peak, lra = measure_loudness(args.ffmpeg, decoded)
            if abs(loudness - -19.0) > 1.0:
                fail(f"decoded channel {channel} loudness is {loudness:.1f} LUFS")
            if true_peak > 0.0:
                fail(f"decoded channel {channel} true peak is {true_peak:.1f} dBTP")
            jump, endpoint_peak = boundary_jump(decoded)
            if jump > 8192:
                fail(f"decoded channel {channel} loop jump is {jump} PCM16")
            decoded_rows.append((channel, title, loudness, true_peak, lra, jump, endpoint_peak))

    print(
        "channel\ttitle\tdecoded_lufs\tdecoded_dbtp\tdecoded_lra\tloop_jump_pcm16\tendpoint_peak_pcm16"
    )
    for row in decoded_rows:
        print(*row, sep="\t")
    print(
        f"Zoomies XA validated: 4 channels, 256s, 37800 Hz stereo 8-bit, "
        f"{expected_sectors} sectors, headers={dict(header_counts)}"
    )


if __name__ == "__main__":
    main()
