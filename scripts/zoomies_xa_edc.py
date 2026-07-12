#!/usr/bin/env python3
"""Validate or repair Mode 2 Form 2 EDC words in a 2336-byte XA stream."""

from __future__ import annotations

import argparse
from pathlib import Path


SECTOR_BYTES = 2336
FORM2_WITHOUT_EDC_BYTES = 2332
MODE2_FORM2 = 1 << 5
SECTOR_EOF = 1 << 7
EDC_POLYNOMIAL = 0xD8018001


def _build_edc_table() -> tuple[int, ...]:
    table = []
    for value in range(256):
        result = value
        for _ in range(8):
            result = (result >> 1) ^ (EDC_POLYNOMIAL if result & 1 else 0)
        table.append(result)
    return tuple(table)


EDC_TABLE = _build_edc_table()


def cdrom_edc(data: bytes | bytearray | memoryview) -> int:
    result = 0
    for value in data:
        result = (result >> 8) ^ EDC_TABLE[(result ^ value) & 0xFF]
    return result


def expected_form2_edc(sector: bytes | bytearray | memoryview) -> bytes:
    if len(sector) != SECTOR_BYTES:
        raise ValueError(f"Form 2 sector has {len(sector)} bytes, expected {SECTOR_BYTES}")
    return cdrom_edc(sector[:FORM2_WITHOUT_EDC_BYTES]).to_bytes(4, "little")


def scan_form2_edc(path: Path, *, rewrite: bool) -> tuple[int, int, int]:
    size = path.stat().st_size
    if size == 0 or size % SECTOR_BYTES:
        raise ValueError(f"{path} is not a non-empty {SECTOR_BYTES}-byte-sector stream")

    form2_count = 0
    terminal_count = 0
    repaired_count = 0
    mode = "r+b" if rewrite else "rb"
    with path.open(mode) as stream:
        for sector_index in range(size // SECTOR_BYTES):
            sector = bytearray(stream.read(SECTOR_BYTES))
            if len(sector) != SECTOR_BYTES:
                raise ValueError(f"short sector at index {sector_index}")
            if sector[:4] != sector[4:8]:
                raise ValueError(f"duplicated XA subheader differs at sector {sector_index}")
            if not (sector[2] & MODE2_FORM2):
                continue

            form2_count += 1
            if not (sector[2] & SECTOR_EOF):
                continue
            terminal_count += 1
            expected = expected_form2_edc(sector)
            if sector[FORM2_WITHOUT_EDC_BYTES:] == expected:
                continue
            if not rewrite:
                raise ValueError(f"invalid Form 2 EDC at sector {sector_index}")
            stream.seek(-4, 1)
            stream.write(expected)
            repaired_count += 1

    return form2_count, terminal_count, repaired_count


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("path", type=Path)
    parser.add_argument(
        "--rewrite",
        action="store_true",
        help="replace invalid terminal Form 2 EDC words",
    )
    return parser.parse_args()


def main() -> None:
    args = parse_args()
    try:
        form2_count, terminal_count, repaired_count = scan_form2_edc(
            args.path,
            rewrite=args.rewrite,
        )
    except (OSError, ValueError) as exc:
        raise SystemExit(f"Zoomies XA EDC check failed: {exc}") from exc
    print(
        f"Zoomies XA EDC ok: {form2_count} Form 2 sectors, "
        f"{terminal_count} terminal EDCs checked, {repaired_count} repaired"
    )


if __name__ == "__main__":
    main()
