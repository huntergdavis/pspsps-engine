#!/usr/bin/env python3
"""Headless tests for the pspsps asset compiler."""

from __future__ import annotations

import json
import subprocess
import sys
from pathlib import Path


def main(argv: list[str]) -> int:
    repo = Path(argv[0])
    scamper_root = repo.parent / "scamper-engine"
    if not scamper_root.exists():
        print(f"skip: {scamper_root} is not available")
        return 77

    assetc = repo / "tools/assetc/assetc.py"
    golden_path = repo / "tests/goldens/scamper_initial_sprites.json"
    out = subprocess.check_output(
        [
            sys.executable,
            str(assetc),
            "scamper-sprite-pack",
            "--scamper-root",
            str(scamper_root),
        ],
        text=True,
    )
    actual = json.loads(out)
    golden = json.loads(golden_path.read_text(encoding="utf-8"))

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

    print("assetc_initial_sprites: ok")
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
