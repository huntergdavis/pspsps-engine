#!/usr/bin/env python3
"""Headless tests for the pspsps asset compiler."""

from __future__ import annotations

import json
import binascii
import subprocess
import sys
import tempfile
import struct
from pathlib import Path


def parse_p2d(path: Path) -> dict[str, object]:
    data = path.read_bytes()
    header = struct.unpack_from("<4sHHIIIIII", data, 0)
    magic, version, kind, chunk_count, header_size, toc_size, file_size, alignment, _reserved = header
    assert magic == b"P2D\0"
    assert version == 1
    assert header_size == 32
    assert alignment == 2048
    assert file_size == len(data)
    assert file_size % alignment == 0
    assert toc_size == header_size + chunk_count * 32

    chunks = []
    for index in range(chunk_count):
        offset = header_size + index * 32
        raw = struct.unpack_from("<4s4sIIIIHHI", data, offset)
        chunk_type, memory, chunk_offset, compressed_size, uncompressed_size, crc32, flags, chunk_alignment, _ = raw
        payload = data[chunk_offset:chunk_offset + compressed_size]
        assert chunk_offset % alignment == 0
        assert chunk_alignment == alignment
        assert flags == 0
        assert compressed_size == uncompressed_size
        assert binascii.crc32(payload) & 0xFFFFFFFF == crc32
        chunks.append(
            {
                "type": chunk_type.decode("ascii"),
                "memory": memory.decode("ascii").strip(),
                "offset": chunk_offset,
                "size": compressed_size,
                "crc32": crc32,
            }
        )

    return {
        "kind": kind,
        "chunk_count": chunk_count,
        "chunks": chunks,
        "size_bytes": file_size,
    }


def main(argv: list[str]) -> int:
    repo = Path(argv[0])
    assetc = repo / "tools/assetc/assetc.py"
    resident_sfx_source = repo / "assets/raw/audio/resident_sfx.json"
    resident_sfx_golden_path = repo / "tests/goldens/ps1_resident_sfx_manifest.json"
    expected_sfx_ids = [
        "ui_move",
        "ui_confirm",
        "ui_back",
        "jump",
        "pickup",
        "stomp",
        "respawn",
        "goal",
    ]
    with tempfile.TemporaryDirectory() as tmp:
        tmp_path = Path(tmp)
        c_out = tmp_path / "p3_ps1_audio_bank.c"
        h_out = tmp_path / "p3_ps1_audio_bank.h"
        manifest_out = tmp_path / "ps1_resident_sfx_manifest.json"
        subprocess.check_call(
            [
                sys.executable,
                str(assetc),
                "resident-sfx-bank",
                "--source",
                str(resident_sfx_source),
                "--c-out",
                str(c_out),
                "--h-out",
                str(h_out),
                "--manifest-out",
                str(manifest_out),
            ]
        )
        actual_manifest = json.loads(manifest_out.read_text(encoding="utf-8"))
        golden_manifest = json.loads(resident_sfx_golden_path.read_text(encoding="utf-8"))
        assert actual_manifest == golden_manifest
        assert actual_manifest["format"] == "pspsps-ps1-resident-sfx-v1"
        assert actual_manifest["sample_bytes"] == 64
        assert actual_manifest["stats"] == {"bank_bytes": 512, "slots": 8}
        assert [sample["id"] for sample in actual_manifest["samples"]] == expected_sfx_ids
        assert all(sample["byte_count"] == 64 for sample in actual_manifest["samples"])
        assert all(4000 <= sample["sample_rate"] <= 44100 for sample in actual_manifest["samples"])
        assert actual_manifest["stats"]["bank_bytes"] <= actual_manifest["budgets"]["max_bank_bytes"]
        assert "p3_ps1_audio_resident_bank" in c_out.read_text(encoding="utf-8")
        assert "#define P3_PS1_AUDIO_BANK_BYTES 512u" in h_out.read_text(encoding="utf-8")

    scamper_root = repo.parent / "scamper-engine"
    if not scamper_root.exists():
        print(f"skip: {scamper_root} is not available")
        return 77

    sprite_golden_path = repo / "tests/goldens/scamper_initial_sprites.json"
    sprite_out = subprocess.check_output(
        [
            sys.executable,
            str(assetc),
            "scamper-sprite-pack",
            "--scamper-root",
            str(scamper_root),
        ],
        text=True,
    )
    actual = json.loads(sprite_out)
    golden = json.loads(sprite_golden_path.read_text(encoding="utf-8"))

    assert actual == golden
    assert actual["format"] == "pspsps-sprite-pack-v1"
    assert actual["count"] == 15
    assert actual["stats"]["frames"] == 74
    assert actual["stats"]["pixels"] == 4956
    assert actual["stats"]["max_palette_entries"] <= actual["budgets"]["max_colors_per_sprite"]

    sprite_ids = [sprite["id"] for sprite in actual["sprites"]]
    assert sprite_ids == [
        "munchii",
        "boneling",
        "rollo",
        "kibble",
        "big_kibble",
        "prickle",
        "springer",
        "flutter_collar",
        "swooper",
        "trampoline",
        "lift",
        "star_bone",
        "steak",
        "chaser",
        "zoomies_treat",
    ]
    for sprite in actual["sprites"]:
        assert sprite["width"] * sprite["height"] <= actual["budgets"]["max_frame_pixels"]
        assert len(sprite["palette"]) == sprite["stats"]["palette_entries"]

    level_golden_path = repo / "tests/goldens/scamper_yard_romp_1_level.json"
    level_out = subprocess.check_output(
        [
            sys.executable,
            str(assetc),
            "scamper-level",
            "--scamper-root",
            str(scamper_root),
        ],
        text=True,
    )
    actual_level = json.loads(level_out)
    golden_level = json.loads(level_golden_path.read_text(encoding="utf-8"))

    assert actual_level == golden_level
    assert actual_level["format"] == "pspsps-level-v1"
    assert actual_level["level"]["id"] == "yard-romp-1"
    assert actual_level["level"]["width"] == 64
    assert actual_level["level"]["height"] == 15
    assert actual_level["level"]["spawn"] == {"x": 2, "y": 12}
    assert actual_level["level"]["goal"] == {"kind": "flag", "x": 62, "y": 3}
    assert actual_level["stats"] == {
        "tile_spans": 21,
        "tile_cells": 150,
        "entities": 17,
        "checkpoints": 2,
    }
    assert actual_level["stats"]["entities"] <= actual_level["budgets"]["max_entities"]
    assert actual_level["stats"]["tile_spans"] <= actual_level["budgets"]["max_tile_spans"]

    ps1_manifest_golden_path = repo / "tests/goldens/ps1_sprite_assets_manifest.json"
    with tempfile.TemporaryDirectory() as tmp:
        tmp_path = Path(tmp)
        c_out = tmp_path / "p3_ps1_sprite_assets.c"
        h_out = tmp_path / "p3_ps1_sprite_assets.h"
        manifest_out = tmp_path / "ps1_sprite_assets_manifest.json"
        subprocess.check_call(
            [
                sys.executable,
                str(assetc),
                "scamper-ps1-sprites",
                "--scamper-root",
                str(scamper_root),
                "--c-out",
                str(c_out),
                "--h-out",
                str(h_out),
                "--manifest-out",
                str(manifest_out),
            ]
        )
        actual_manifest = json.loads(manifest_out.read_text(encoding="utf-8"))
        golden_manifest = json.loads(ps1_manifest_golden_path.read_text(encoding="utf-8"))
        assert actual_manifest == golden_manifest
        assert "p3_ps1_sprite_atlas_words" in c_out.read_text(encoding="utf-8")
        assert "#define P3_PS1_SPRITE_FRAME_COUNT 74" in h_out.read_text(encoding="utf-8")
        assert actual_manifest["stats"]["vram_bytes"] <= actual_manifest["budgets"]["max_vram_bytes"]
        assert actual_manifest["texture_vram"]["h"] <= actual_manifest["budgets"]["max_atlas_height"]
        assert actual_manifest["sprites"][0]["id"] == "munchii"
        assert actual_manifest["sprites"][0]["width"] == 57
        assert actual_manifest["sprites"][-1]["id"] == "zoomies_treat"

    p2d_manifest_golden_path = repo / "tests/goldens/p2d_bundles_manifest.json"
    with tempfile.TemporaryDirectory() as tmp:
        tmp_path = Path(tmp)
        out_dir = tmp_path / "assets"
        manifest_out = tmp_path / "p2d_bundles_manifest.json"
        subprocess.check_call(
            [
                sys.executable,
                str(assetc),
                "p2d-bundles",
                "--scamper-root",
                str(scamper_root),
                "--out-dir",
                str(out_dir),
                "--manifest-out",
                str(manifest_out),
            ]
        )
        p2d_manifest = json.loads(manifest_out.read_text(encoding="utf-8"))
        p2d_golden = json.loads(p2d_manifest_golden_path.read_text(encoding="utf-8"))
        assert p2d_manifest == p2d_golden
        assert p2d_manifest["format"] == "pspsps-p2d-bundles-v1"
        assert p2d_manifest["alignment"] == 2048

        common = parse_p2d(out_dir / "COMMON.P2D")
        level = parse_p2d(out_dir / "LEVEL001.P2D")
        assert common["kind"] == 1
        assert level["kind"] == 2
        assert [chunk["type"] for chunk in common["chunks"]] == ["SPAT", "SPCL", "SPFR", "SPAS"]
        assert [chunk["type"] for chunk in level["chunks"]] == [
            "LVHD",
            "LTYP",
            "ETYP",
            "LVTL",
            "LENT",
            "LCHK",
            "EPRP",
            "PKEY",
            "PVAL",
        ]
        assert common["size_bytes"] == p2d_manifest["bundles"][0]["size_bytes"]
        assert level["size_bytes"] == p2d_manifest["bundles"][1]["size_bytes"]
        assert common["chunks"] == p2d_manifest["bundles"][0]["chunks"]
        assert level["chunks"] == p2d_manifest["bundles"][1]["chunks"]
        assert p2d_manifest["stats"]["sprite_vram_bytes"] <= p2d_manifest["budgets"]["max_sprite_vram_bytes"]
        assert p2d_manifest["stats"]["level_tile_spans"] <= p2d_manifest["budgets"]["max_level_tile_spans"]
        assert p2d_manifest["stats"]["level_entities"] <= p2d_manifest["budgets"]["max_level_entities"]

    print("assetc_scamper_imports: ok")
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
