#!/usr/bin/env python3
"""Headless tests for the pspsps asset compiler."""

from __future__ import annotations

import json
import subprocess
import sys
import tempfile
from pathlib import Path


def main(argv: list[str]) -> int:
    repo = Path(argv[0])
    scamper_root = repo.parent / "scamper-engine"
    if not scamper_root.exists():
        print(f"skip: {scamper_root} is not available")
        return 77

    assetc = repo / "tools/assetc/assetc.py"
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
    assert actual["count"] == 4
    assert actual["stats"]["frames"] == 46
    assert actual["stats"]["pixels"] == 4620
    assert actual["stats"]["max_palette_entries"] <= actual["budgets"]["max_colors_per_sprite"]

    sprite_ids = [sprite["id"] for sprite in actual["sprites"]]
    assert sprite_ids == ["munchii", "prickle", "steak", "swooper"]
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
        assert "#define P3_PS1_SPRITE_FRAME_COUNT 46" in h_out.read_text(encoding="utf-8")
        assert actual_manifest["stats"]["vram_bytes"] <= actual_manifest["budgets"]["max_vram_bytes"]
        assert actual_manifest["texture_vram"]["h"] <= actual_manifest["budgets"]["max_atlas_height"]
        assert actual_manifest["sprites"][0]["id"] == "munchii"
        assert actual_manifest["sprites"][0]["width"] == 57

    print("assetc_scamper_imports: ok")
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
