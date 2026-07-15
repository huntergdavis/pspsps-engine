#!/usr/bin/env python3
"""pspsps offline asset compiler scaffold."""

from __future__ import annotations

import argparse
import ast
import binascii
import hashlib
import json
import re
import struct
import sys
from pathlib import Path

YARD_ROMP_SPRITES = (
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
)
MAX_4BPP_COLORS = 16
PS1_ATLAS_WIDTH_PIXELS = 256
PS1_TEXTURE_VRAM_X = 640
PS1_TEXTURE_VRAM_Y = 0
PS1_CLUT_VRAM_X = 640
PS1_CLUT_VRAM_Y = 240
P2D_VERSION = 1
P2D_ALIGNMENT = 2048
P2D_HEADER_SIZE = 32
P2D_CHUNK_RECORD_SIZE = 32
P2D_KIND_COMMON = 1
P2D_KIND_LEVEL = 2
RESIDENT_SFX_IDS = (
    "ui_move",
    "ui_confirm",
    "ui_back",
    "jump",
    "pickup",
    "stomp",
    "respawn",
    "goal",
    "oops_1950s",
    "oops_1980s",
    "oops_2000s",
    "oops_modern",
    "good_boy_1950s",
    "good_boy_1980s",
    "good_boy_2000s",
    "good_boy_modern",
)
RESIDENT_SFX_ALIGNMENT = 64
RESIDENT_SFX_BUDGET_BYTES = 64 * 1024
RESIDENT_SFX_SOURCE_FORMAT = "zoomies-resident-sfx-source-v2"
RESIDENT_SFX_BANK_FORMAT = "zoomies-ps1-resident-sfx-v2"


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(prog="assetc")
    parser.add_argument("--version", action="store_true", help="print tool version")
    subparsers = parser.add_subparsers(dest="command")
    subparsers.add_parser("help", help="show this help")

    scamper_sprites = subparsers.add_parser(
        "scamper-sprites",
        help="export scamper-engine sprite registry metadata as JSON",
    )
    scamper_sprites.add_argument(
        "--scamper-root",
        default="../scamper-engine",
        help="path to scamper-engine checkout",
    )
    scamper_sprites.add_argument(
        "--out",
        default="-",
        help="output JSON path, or '-' for stdout",
    )

    scamper_sprite_pack = subparsers.add_parser(
        "scamper-sprite-pack",
        help="convert selected scamper glyph sprites to indexed PS1-ready JSON",
    )
    scamper_sprite_pack.add_argument(
        "--scamper-root",
        default="../scamper-engine",
        help="path to scamper-engine checkout",
    )
    scamper_sprite_pack.add_argument(
        "--sprites",
        default=",".join(YARD_ROMP_SPRITES),
        help="comma-separated sprite ids to convert",
    )
    scamper_sprite_pack.add_argument(
        "--out",
        default="-",
        help="output JSON path, or '-' for stdout",
    )

    scamper_level = subparsers.add_parser(
        "scamper-level",
        help="convert a scamper .lvl file to pspsps level JSON",
    )
    scamper_level.add_argument(
        "--scamper-root",
        default="../scamper-engine",
        help="path to scamper-engine checkout",
    )
    scamper_level.add_argument(
        "--level",
        default="games/supermunchii/levels/yard-romp-1.lvl",
        help="level path, absolute or relative to scamper root",
    )
    scamper_level.add_argument(
        "--out",
        default="-",
        help="output JSON path, or '-' for stdout",
    )

    scamper_ps1_sprites = subparsers.add_parser(
        "scamper-ps1-sprites",
        help="emit PS1 4bpp sprite atlas C data and a manifest",
    )
    scamper_ps1_sprites.add_argument(
        "--scamper-root",
        default="../scamper-engine",
        help="path to scamper-engine checkout",
    )
    scamper_ps1_sprites.add_argument(
        "--sprites",
        default=",".join(YARD_ROMP_SPRITES),
        help="comma-separated sprite ids to convert",
    )
    scamper_ps1_sprites.add_argument(
        "--scale",
        type=int,
        default=3,
        help="integer glyph-to-pixel scale for PS1 sprite textures",
    )
    scamper_ps1_sprites.add_argument("--c-out", required=True, help="generated C output path")
    scamper_ps1_sprites.add_argument("--h-out", required=True, help="generated header output path")
    scamper_ps1_sprites.add_argument("--manifest-out", required=True, help="generated JSON manifest path")

    p2d_bundles = subparsers.add_parser(
        "p2d-bundles",
        help="emit initial binary COMMON.P2D and LEVEL001.P2D bundles",
    )
    p2d_bundles.add_argument(
        "--scamper-root",
        default="../scamper-engine",
        help="path to scamper-engine checkout",
    )
    p2d_bundles.add_argument(
        "--level",
        default="games/supermunchii/levels/yard-romp-1.lvl",
        help="level path, absolute or relative to scamper root",
    )
    p2d_bundles.add_argument(
        "--sprites",
        default=",".join(YARD_ROMP_SPRITES),
        help="comma-separated sprite ids to convert",
    )
    p2d_bundles.add_argument(
        "--scale",
        type=int,
        default=3,
        help="integer glyph-to-pixel scale for PS1 sprite textures",
    )
    p2d_bundles.add_argument("--out-dir", required=True, help="directory for COMMON.P2D and LEVEL001.P2D")
    p2d_bundles.add_argument("--manifest-out", required=True, help="generated JSON manifest path")

    resident_sfx = subparsers.add_parser(
        "resident-sfx-bank",
        help="emit generated PS1 resident SFX bank C data and a manifest",
    )
    resident_sfx.add_argument(
        "--source",
        default="assets/raw/audio/resident_sfx.json",
        help="resident SFX source spec JSON",
    )
    resident_sfx.add_argument("--c-out", required=True, help="generated C output path")
    resident_sfx.add_argument("--h-out", required=True, help="generated header output path")
    resident_sfx.add_argument("--manifest-out", required=True, help="generated JSON manifest path")
    return parser


def _parse_munchii_consts(path: Path) -> dict[str, int]:
    text = path.read_text(encoding="utf-8")
    consts: dict[str, int] = {}
    for name, value in re.findall(r"pub const (W|H): usize = ([0-9]+);", text):
        consts[f"munchii::{name}"] = int(value)
    return consts


def _field(body: str, name: str) -> str:
    match = re.search(rf"\b{name}:\s*([^,]+)", body)
    if not match:
        raise ValueError(f"missing Sprite field {name!r}: {body}")
    return match.group(1).strip()


def _string_field(body: str, name: str) -> str:
    value = _field(body, name)
    match = re.fullmatch(r'"([^"]+)"', value)
    if not match:
        raise ValueError(f"field {name!r} is not a string: {value}")
    return match.group(1)


def _dimension(value: str, consts: dict[str, int]) -> int:
    if value.isdigit():
        return int(value)
    if value in consts:
        return consts[value]
    raise ValueError(f"unknown sprite dimension expression: {value}")


def _find_array_body(text: str, const_name: str) -> str:
    match = re.search(rf"(?:pub\s+)?const\s+{re.escape(const_name)}\b", text)
    if not match:
        raise ValueError(f"missing const array {const_name}")

    eq = text.index("=", match.end())
    start = text.index("[", eq)
    depth = 0
    body_start = start + 1
    in_string = False
    escaped = False

    for i in range(start, len(text)):
        ch = text[i]
        if in_string:
            if escaped:
                escaped = False
            elif ch == "\\":
                escaped = True
            elif ch == '"':
                in_string = False
            continue

        if ch == '"':
            in_string = True
        elif ch == "[":
            depth += 1
            if depth == 1:
                body_start = i + 1
        elif ch == "]":
            depth -= 1
            if depth == 0:
                return text[body_start:i]

    raise ValueError(f"unterminated array for {const_name}")


def _parse_rust_strings(text: str) -> list[str]:
    rows: list[str] = []
    for match in re.finditer(r'"((?:\\.|[^"\\])*)"', text):
        rows.append(ast.literal_eval(f'"{match.group(1)}"'))
    return rows


def _parse_frame_array(text: str, const_name: str) -> list[list[str]]:
    body = _find_array_body(text, const_name)
    frames: list[list[str]] = []
    index = 0
    while index < len(body):
        amp = body.find("&", index)
        if amp < 0:
            break
        start = body.find("[", amp + 1)
        if start < 0:
            break
        if body[amp + 1:start].strip():
            index = amp + 1
            continue

        depth = 0
        in_string = False
        escaped = False
        end = -1
        for pos in range(start, len(body)):
            ch = body[pos]
            if in_string:
                if escaped:
                    escaped = False
                elif ch == "\\":
                    escaped = True
                elif ch == '"':
                    in_string = False
                continue

            if ch == '"':
                in_string = True
            elif ch == "[":
                depth += 1
            elif ch == "]":
                depth -= 1
                if depth == 0:
                    end = pos
                    break

        if end < 0:
            raise ValueError(f"unterminated frame in {const_name}")

        rows = _parse_rust_strings(body[start + 1:end])
        if rows:
            frames.append(rows)
        index = end + 1
    if not frames:
        raise ValueError(f"no frames parsed for {const_name}")
    return frames


def _anim_field(body: str, name: str) -> str:
    match = re.search(rf"\b{name}:\s*([^,}}]+)", body)
    if not match:
        raise ValueError(f"missing Anim field {name!r}: {body}")
    return match.group(1).strip()


def _parse_anim_array(text: str, const_name: str) -> list[dict[str, object]]:
    body = _find_array_body(text, const_name)
    anims: list[dict[str, object]] = []
    for match in re.finditer(r"Anim\s*\{([^}]+)\}", body, re.DOTALL):
        anim_body = match.group(1)
        name = _anim_field(anim_body, "name")
        fps = _anim_field(anim_body, "fps")
        frames = _anim_field(anim_body, "frames")
        name_match = re.fullmatch(r'"([^"]+)"', name)
        if not name_match or not fps.isdigit():
            raise ValueError(f"bad Anim expression: {anim_body}")
        anims.append(
            {
                "name": name_match.group(1),
                "fps": int(fps),
                "frames_const": frames,
            }
        )
    if not anims:
        raise ValueError(f"no animations parsed for {const_name}")
    return anims


def _rgb_for_palette_func(func_name: str, glyph: str) -> tuple[int, int, int]:
    if func_name == "munchii::beagle_rgb":
        if glyph in "@o^xX-":
            return (28, 22, 18)
        if glyph in "=_":
            return (238, 230, 214)
        return (156, 102, 58)

    if func_name == "bone_rgb":
        if glyph == "o":
            return (40, 32, 28)
        return (236, 230, 212)

    if func_name == "rollo_rgb":
        if glyph == "o":
            return (26, 26, 38)
        return (122, 132, 156)

    if func_name == "kibble_rgb":
        if glyph in ".*":
            return (244, 224, 150)
        return (150, 96, 52)

    if func_name == "prickle_rgb":
        if glyph == "o":
            return (18, 14, 22)
        if glyph in "^/\\":
            return (198, 90, 178)
        return (122, 60, 120)

    if func_name == "springer_rgb":
        if glyph == "o":
            return (16, 22, 14)
        return (96, 184, 86)

    if func_name == "flutter_rgb":
        if glyph == "o":
            return (240, 200, 90)
        if glyph in "\\/\"":
            return (210, 235, 255)
        return (150, 200, 240)

    if func_name == "steak_rgb":
        if glyph == "#":
            return (188, 64, 52)
        if glyph in "()":
            return (120, 50, 38)
        return (236, 214, 196)

    if func_name == "swooper_rgb":
        if glyph == "o":
            return (20, 16, 24)
        if glyph in "^v":
            return (208, 196, 224)
        return (150, 120, 168)

    if func_name == "trampoline_rgb":
        if glyph in "=~":
            return (90, 230, 200)
        return (60, 120, 110)

    if func_name == "lift_rgb":
        if glyph in "#:":
            return (196, 188, 170)
        if glyph == "|":
            return (130, 130, 138)
        return (150, 144, 132)

    if func_name == "star_rgb":
        if glyph in "*\\/":
            return (255, 244, 150)
        return (240, 232, 200)

    if func_name == "chaser_rgb":
        if glyph == "o":
            return (18, 14, 14)
        if glyph in "wW":
            return (232, 220, 206)
        return (192, 72, 56)

    if func_name == "treat_rgb":
        if glyph == "*":
            return (255, 236, 150)
        return (236, 196, 84)

    raise ValueError(f"no palette conversion for {func_name}")


def _ps1_bgr555(rgb: tuple[int, int, int]) -> int:
    red, green, blue = rgb
    return (red >> 3) | ((green >> 3) << 5) | ((blue >> 3) << 10)


def _pack_sprite(sprite: dict[str, object], source_text: str, anim_const: str) -> dict[str, object]:
    width = int(sprite["width"])
    height = int(sprite["height"])
    palette_func = str(sprite["palette"])
    anims = _parse_anim_array(source_text, anim_const)
    glyph_indices: dict[str, int] = {" ": 0}
    color_indices: dict[tuple[int, int, int], int] = {(0, 0, 0): 0}
    glyphs_by_index: list[list[str]] = [[" "]]
    packed_anims = []
    total_pixels = 0
    total_frames = 0

    for anim in anims:
        frames = _parse_frame_array(source_text, str(anim["frames_const"]))
        packed_frames = []
        for frame_index, rows in enumerate(frames):
            if len(rows) != height:
                raise ValueError(
                    f"{sprite['id']}/{anim['name']} frame {frame_index}: "
                    f"{len(rows)} rows, expected {height}"
                )

            indexed_rows = []
            glyph_rows = []
            for row in rows:
                row_width = len(row)
                if row_width > width:
                    raise ValueError(
                        f"{sprite['id']}/{anim['name']} frame {frame_index}: "
                        f"row is {row_width} columns, expected <= {width}"
                    )
                padded = row + (" " * (width - row_width))
                glyph_rows.append(padded)
                indexed = []
                for glyph in padded:
                    if glyph not in glyph_indices:
                        rgb = _rgb_for_palette_func(palette_func, glyph)
                        if rgb not in color_indices:
                            color_indices[rgb] = len(color_indices)
                            glyphs_by_index.append([])
                        glyph_indices[glyph] = color_indices[rgb]
                        glyphs_by_index[glyph_indices[glyph]].append(glyph)
                    index = glyph_indices[glyph]
                    if index >= MAX_4BPP_COLORS:
                        raise ValueError(f"{sprite['id']} exceeds {MAX_4BPP_COLORS}-color 4bpp CLUT")
                    indexed.append(f"{index:X}")
                indexed_rows.append("".join(indexed))
            packed_frames.append({"glyph_rows": glyph_rows, "rows": indexed_rows})
            total_frames += 1
            total_pixels += width * height

        packed_anims.append(
            {
                "name": anim["name"],
                "fps": anim["fps"],
                "frames": packed_frames,
            }
        )

    palette = []
    for rgb, index in sorted(color_indices.items(), key=lambda item: item[1]):
        palette.append(
            {
                "index": index,
                "glyphs": "".join(glyphs_by_index[index]),
                "rgb": list(rgb),
                "ps1_bgr555": _ps1_bgr555(rgb),
            }
        )

    return {
        "id": sprite["id"],
        "role": sprite["role"],
        "width": width,
        "height": height,
        "palette": palette,
        "animations": packed_anims,
        "stats": {
            "frames": total_frames,
            "pixels": total_pixels,
            "palette_entries": len(palette),
        },
    }


def export_scamper_sprites(scamper_root: Path) -> dict[str, object]:
    sprite_path = scamper_root / "engine/src/sprite.rs"
    munchii_path = scamper_root / "engine/src/munchii.rs"
    sprite_text = sprite_path.read_text(encoding="utf-8")
    registry_start = sprite_text.index("pub const ALL")
    sprite_text = sprite_text[registry_start:]
    consts = _parse_munchii_consts(munchii_path)
    sprites = []

    for match in re.finditer(r"Sprite\s*\{([^}]+)\}", sprite_text):
        body = match.group(1)
        role_value = _field(body, "role")
        role_match = re.fullmatch(r"Role::([A-Za-z_][A-Za-z0-9_]*)", role_value)
        if not role_match:
            raise ValueError(f"bad role expression: {role_value}")

        sprites.append(
            {
                "id": _string_field(body, "id"),
                "role": role_match.group(1).lower(),
                "width": _dimension(_field(body, "w"), consts),
                "height": _dimension(_field(body, "h"), consts),
                "animations": _field(body, "anims"),
                "palette": _field(body, "palette"),
            }
        )

    return {
        "source": {
            "sprite_registry": str(sprite_path),
            "munchii": str(munchii_path),
        },
        "count": len(sprites),
        "sprites": sprites,
    }


def export_scamper_sprite_pack(scamper_root: Path, sprite_ids: list[str]) -> dict[str, object]:
    sprite_path = scamper_root / "engine/src/sprite.rs"
    munchii_path = scamper_root / "engine/src/munchii.rs"
    sprite_text = sprite_path.read_text(encoding="utf-8")
    munchii_text = munchii_path.read_text(encoding="utf-8")
    registry = export_scamper_sprites(scamper_root)
    sprites_by_id = {str(sprite["id"]): sprite for sprite in registry["sprites"]}  # type: ignore[index]
    packed_sprites = []

    for sprite_id in sprite_ids:
        if sprite_id not in sprites_by_id:
            raise ValueError(f"unknown scamper sprite id: {sprite_id}")
        sprite = sprites_by_id[sprite_id]
        anim_ref = str(sprite["animations"])
        if anim_ref == "munchii::ALL":
            packed_sprites.append(_pack_sprite(sprite, munchii_text, "ALL"))
        else:
            packed_sprites.append(_pack_sprite(sprite, sprite_text, anim_ref))

    return {
        "format": "pspsps-sprite-pack-v1",
        "source": {
            "sprite_registry": str(sprite_path),
            "munchii": str(munchii_path),
        },
        "budgets": {
            "max_colors_per_sprite": MAX_4BPP_COLORS,
            "max_frame_pixels": 256,
        },
        "count": len(packed_sprites),
        "stats": {
            "frames": sum(int(sprite["stats"]["frames"]) for sprite in packed_sprites),  # type: ignore[index]
            "pixels": sum(int(sprite["stats"]["pixels"]) for sprite in packed_sprites),  # type: ignore[index]
            "max_palette_entries": max(int(sprite["stats"]["palette_entries"]) for sprite in packed_sprites),  # type: ignore[index]
        },
        "sprites": packed_sprites,
    }


def _parse_int(value: str, context: str) -> int:
    try:
        return int(value)
    except ValueError as exc:
        raise ValueError(f"{context} must be an integer: {value}") from exc


def _resolve_level_path(scamper_root: Path, level_path: str) -> Path:
    path = Path(level_path)
    if path.is_absolute():
        return path
    return scamper_root / path


def export_scamper_level(scamper_root: Path, level_path: str) -> dict[str, object]:
    path = _resolve_level_path(scamper_root, level_path)
    lines = path.read_text(encoding="utf-8").splitlines()
    first = next((line.strip() for line in lines if line.strip()), "")
    if first != "scamper-level v1":
        raise ValueError(f"not a scamper-level v1 file: {path}")

    level: dict[str, object] = {
        "id": "",
        "theme": "overworld",
        "width": 0,
        "height": 0,
        "spawn": {"x": 0, "y": 0},
        "goal": None,
        "medals": None,
        "tiles": [],
        "entities": [],
        "checkpoints": [],
    }

    for line_number, raw in enumerate(lines, start=1):
        line = raw.strip()
        if not line or line.startswith("#") or line == "scamper-level v1":
            continue
        parts = line.split()
        tag = parts[0]
        try:
            if tag == "id":
                level["id"] = " ".join(parts[1:])
            elif tag == "theme":
                level["theme"] = parts[1]
            elif tag == "size":
                level["width"] = _parse_int(parts[1], "size width")
                level["height"] = _parse_int(parts[2], "size height")
            elif tag == "spawn":
                level["spawn"] = {
                    "x": _parse_int(parts[1], "spawn x"),
                    "y": _parse_int(parts[2], "spawn y"),
                }
            elif tag == "goal":
                level["goal"] = {
                    "kind": parts[1],
                    "x": _parse_int(parts[2], "goal x"),
                    "y": _parse_int(parts[3], "goal y"),
                }
            elif tag == "medals":
                level["medals"] = {
                    "gold_seconds": _parse_int(parts[1], "medals gold"),
                    "silver_seconds": _parse_int(parts[2], "medals silver"),
                }
            elif tag == "T":
                level["tiles"].append(  # type: ignore[union-attr]
                    {
                        "x": _parse_int(parts[1], "tile x"),
                        "y": _parse_int(parts[2], "tile y"),
                        "len": 1,
                        "kind": parts[3],
                    }
                )
            elif tag == "R":
                level["tiles"].append(  # type: ignore[union-attr]
                    {
                        "x": _parse_int(parts[1], "run x"),
                        "y": _parse_int(parts[2], "run y"),
                        "len": _parse_int(parts[3], "run len"),
                        "kind": parts[4],
                    }
                )
            elif tag == "E":
                props = {}
                for item in parts[4:]:
                    if "=" not in item:
                        raise ValueError(f"bad entity prop: {item}")
                    key, value = item.split("=", 1)
                    props[key] = value
                level["entities"].append(  # type: ignore[union-attr]
                    {
                        "kind": parts[1],
                        "x": _parse_int(parts[2], "entity x"),
                        "y": _parse_int(parts[3], "entity y"),
                        "props": props,
                    }
                )
            elif tag == "C":
                level["checkpoints"].append(  # type: ignore[union-attr]
                    {
                        "x": _parse_int(parts[1], "checkpoint x"),
                        "y": _parse_int(parts[2], "checkpoint y"),
                    }
                )
            else:
                raise ValueError(f"unknown level tag: {tag}")
        except IndexError as exc:
            raise ValueError(f"{path}:{line_number}: malformed {tag} line") from exc

    tiles = level["tiles"]  # type: ignore[assignment]
    entities = level["entities"]  # type: ignore[assignment]
    checkpoints = level["checkpoints"]  # type: ignore[assignment]
    tile_cells = sum(int(tile["len"]) for tile in tiles)

    if int(level["width"]) > 128 or int(level["height"]) > 32:
        raise ValueError(f"{path} exceeds initial PS1 level bounds")
    if len(tiles) > 128 or len(entities) > 64:
        raise ValueError(f"{path} exceeds initial PS1 object budgets")

    return {
        "format": "pspsps-level-v1",
        "source": str(path),
        "budgets": {
            "max_width_tiles": 128,
            "max_height_tiles": 32,
            "max_tile_spans": 128,
            "max_entities": 64,
        },
        "stats": {
            "tile_spans": len(tiles),
            "tile_cells": tile_cells,
            "entities": len(entities),
            "checkpoints": len(checkpoints),
        },
        "level": level,
    }


def _align(value: int, alignment: int) -> int:
    return ((value + alignment - 1) // alignment) * alignment


def _scaled_rows(rows: list[str], scale: int) -> list[list[int]]:
    scaled: list[list[int]] = []
    for row in rows:
        expanded = []
        for ch in row:
            value = int(ch, 16)
            for _ in range(scale):
                expanded.append(value)
        for _ in range(scale):
            scaled.append(expanded[:])
    return scaled


def _pack_ps1_sprite_atlas(pack: dict[str, object], scale: int) -> dict[str, object]:
    if scale <= 0:
        raise ValueError("scale must be positive")

    frames: list[dict[str, int]] = []
    sprite_defs = []
    atlas_rows: list[list[int]] = []
    cursor_x = 0
    cursor_y = 0
    shelf_h = 0

    def ensure_atlas_height(height: int) -> None:
        while len(atlas_rows) < height:
            atlas_rows.append([0] * PS1_ATLAS_WIDTH_PIXELS)

    for sprite in pack["sprites"]:  # type: ignore[index]
        sprite = dict(sprite)  # type: ignore[arg-type]
        frame_start = len(frames)
        for anim in sprite["animations"]:  # type: ignore[index]
            for frame in anim["frames"]:  # type: ignore[index]
                rows = _scaled_rows(frame["rows"], scale)
                frame_h = len(rows)
                frame_w = len(rows[0]) if rows else 0
                packed_w = _align(frame_w, 4)
                if packed_w > PS1_ATLAS_WIDTH_PIXELS:
                    raise ValueError(f"{sprite['id']} frame width {packed_w} exceeds atlas width")
                if cursor_x + packed_w > PS1_ATLAS_WIDTH_PIXELS:
                    cursor_x = 0
                    cursor_y += shelf_h
                    shelf_h = 0
                ensure_atlas_height(cursor_y + frame_h)
                for row_index, row in enumerate(rows):
                    dst = atlas_rows[cursor_y + row_index]
                    for col, value in enumerate(row):
                        dst[cursor_x + col] = value
                frames.append(
                    {
                        "u": cursor_x,
                        "v": cursor_y,
                        "w": frame_w,
                        "h": frame_h,
                    }
                )
                cursor_x += packed_w
                if frame_h > shelf_h:
                    shelf_h = frame_h

        palette = list(sprite["palette"])  # type: ignore[index]
        clut_row = len(sprite_defs)
        clut = [0] * MAX_4BPP_COLORS
        for entry in palette:
            entry = dict(entry)  # type: ignore[arg-type]
            clut[int(entry["index"])] = int(entry["ps1_bgr555"])

        sprite_defs.append(
            {
                "id": sprite["id"],
                "width": int(sprite["width"]) * scale,
                "height": int(sprite["height"]) * scale,
                "clut": clut,
                "clut_x": PS1_CLUT_VRAM_X,
                "clut_y": PS1_CLUT_VRAM_Y + clut_row,
                "frame_start": frame_start,
                "frame_count": len(frames) - frame_start,
            }
        )

    atlas_h = len(atlas_rows)
    if atlas_h <= 0:
        raise ValueError("empty sprite atlas")
    if atlas_h > 256:
        raise ValueError(f"sprite atlas height {atlas_h} exceeds one PS1 texture page")

    atlas_words_16: list[int] = []
    for row in atlas_rows:
        for x in range(0, PS1_ATLAS_WIDTH_PIXELS, 4):
            word = row[x] | (row[x + 1] << 4) | (row[x + 2] << 8) | (row[x + 3] << 12)
            atlas_words_16.append(word)

    clut_words_16: list[int] = []
    for sprite in sprite_defs:
        clut_words_16.extend(sprite["clut"])  # type: ignore[arg-type]

    return {
        "scale": scale,
        "atlas_width_pixels": PS1_ATLAS_WIDTH_PIXELS,
        "atlas_height_pixels": atlas_h,
        "atlas_width_words": PS1_ATLAS_WIDTH_PIXELS // 4,
        "texture_vram_x": PS1_TEXTURE_VRAM_X,
        "texture_vram_y": PS1_TEXTURE_VRAM_Y,
        "clut_vram_x": PS1_CLUT_VRAM_X,
        "clut_vram_y": PS1_CLUT_VRAM_Y,
        "frames": frames,
        "sprites": sprite_defs,
        "atlas_words_16": atlas_words_16,
        "clut_words_16": clut_words_16,
    }


def _pack_u16_to_u32(words: list[int]) -> list[int]:
    out = []
    for i in range(0, len(words), 2):
        lo = words[i]
        hi = words[i + 1] if i + 1 < len(words) else 0
        out.append(lo | (hi << 16))
    return out


def _bytes_u16(values: list[int]) -> bytes:
    return b"".join(struct.pack("<H", value & 0xFFFF) for value in values)


def _fixed_ascii(value: object, length: int) -> bytes:
    raw = str(value).encode("ascii", errors="strict")
    if len(raw) >= length:
        raise ValueError(f"{value!r} exceeds fixed string budget {length - 1}")
    return raw + b"\0" * (length - len(raw))


def _first_seen_indices(values: list[str]) -> tuple[list[str], dict[str, int]]:
    names: list[str] = []
    indices: dict[str, int] = {}
    for value in values:
        if value not in indices:
            indices[value] = len(names)
            names.append(value)
    return names, indices


def _string_table_payload(values: list[str], width: int = 16) -> bytes:
    data = bytearray(struct.pack("<HH", len(values), width))
    for value in values:
        data.extend(_fixed_ascii(value, width))
    return bytes(data)


def _sprite_frames_payload(atlas: dict[str, object]) -> bytes:
    frames = atlas["frames"]  # type: ignore[assignment]
    data = bytearray(struct.pack("<HH", len(frames), 8))
    for frame in frames:
        data.extend(struct.pack("<HHHH", frame["u"], frame["v"], frame["w"], frame["h"]))
    return bytes(data)


def _sprite_assets_payload(atlas: dict[str, object]) -> bytes:
    sprites = atlas["sprites"]  # type: ignore[assignment]
    data = bytearray(struct.pack("<HH", len(sprites), 32))
    for sprite in sprites:
        data.extend(_fixed_ascii(sprite["id"], 24))
        data.extend(
            struct.pack(
                "<HHHH",
                sprite["clut_x"],
                sprite["clut_y"],
                sprite["frame_start"],
                sprite["frame_count"],
            )
        )
    return bytes(data)


def _level_header_payload(level_doc: dict[str, object], tile_cells: int) -> bytes:
    level = level_doc["level"]  # type: ignore[index]
    goal = level["goal"] or {"kind": "", "x": 0, "y": 0}  # type: ignore[index]
    medals = level["medals"] or {"gold_seconds": 0, "silver_seconds": 0}  # type: ignore[index]
    tiles = level["tiles"]  # type: ignore[index]
    entities = level["entities"]  # type: ignore[index]
    checkpoints = level["checkpoints"]  # type: ignore[index]
    data = bytearray()
    data.extend(_fixed_ascii(level["id"], 32))  # type: ignore[index]
    data.extend(_fixed_ascii(level["theme"], 16))  # type: ignore[index]
    data.extend(
        struct.pack(
            "<HHHHHHHHHHHH",
            int(level["width"]),  # type: ignore[index]
            int(level["height"]),  # type: ignore[index]
            int(level["spawn"]["x"]),  # type: ignore[index]
            int(level["spawn"]["y"]),  # type: ignore[index]
            int(goal["x"]),
            int(goal["y"]),
            int(medals["gold_seconds"]),
            int(medals["silver_seconds"]),
            len(tiles),
            tile_cells,
            len(entities),
            len(checkpoints),
        )
    )
    return bytes(data)


def _level_tiles_payload(level_doc: dict[str, object], tile_kind_indices: dict[str, int]) -> bytes:
    tiles = level_doc["level"]["tiles"]  # type: ignore[index]
    data = bytearray(struct.pack("<HH", len(tiles), 8))
    for tile in tiles:
        data.extend(
            struct.pack(
                "<HHHH",
                int(tile["x"]),
                int(tile["y"]),
                int(tile["len"]),
                tile_kind_indices[str(tile["kind"])],
            )
        )
    return bytes(data)


def _level_entities_payload(level_doc: dict[str, object], entity_kind_indices: dict[str, int]) -> bytes:
    entities = level_doc["level"]["entities"]  # type: ignore[index]
    data = bytearray(struct.pack("<HH", len(entities), 8))
    for entity in entities:
        data.extend(
            struct.pack(
                "<HHHH",
                int(entity["x"]),
                int(entity["y"]),
                entity_kind_indices[str(entity["kind"])],
                len(entity.get("props", {})),
            )
        )
    return bytes(data)


def _level_checkpoints_payload(level_doc: dict[str, object]) -> bytes:
    checkpoints = level_doc["level"]["checkpoints"]  # type: ignore[index]
    data = bytearray(struct.pack("<HH", len(checkpoints), 4))
    for checkpoint in checkpoints:
        data.extend(struct.pack("<HH", int(checkpoint["x"]), int(checkpoint["y"])))
    return bytes(data)


def _level_props_payload(level_doc: dict[str, object]) -> bytes:
    entities = level_doc["level"]["entities"]  # type: ignore[index]
    keys: list[str] = []
    values: list[str] = []
    prop_records: list[tuple[int, str, str]] = []

    for entity_index, entity in enumerate(entities):
        for key, value in sorted(entity.get("props", {}).items()):
            keys.append(str(key))
            values.append(str(value))
            prop_records.append((entity_index, str(key), str(value)))

    key_names, key_indices = _first_seen_indices(keys)
    value_names, value_indices = _first_seen_indices(values)
    data = bytearray(struct.pack("<HH", len(prop_records), 8))
    for entity_index, key, value in prop_records:
        data.extend(struct.pack("<HHHH", entity_index, key_indices[key], value_indices[value], 0))
    return bytes(data), key_names, value_names


def _p2d_crc(data: bytes) -> int:
    return binascii.crc32(data) & 0xFFFFFFFF


def _p2d_chunk_record(chunk_type: str, memory: str, offset: int, payload: bytes) -> bytes:
    return struct.pack(
        "<4s4sIIIIHHI",
        chunk_type.encode("ascii"),
        memory.encode("ascii"),
        offset,
        len(payload),
        len(payload),
        _p2d_crc(payload),
        0,
        P2D_ALIGNMENT,
        0,
    )


def _write_p2d(path: Path, kind: int, chunks: list[tuple[str, str, bytes]]) -> dict[str, object]:
    toc_size = P2D_HEADER_SIZE + len(chunks) * P2D_CHUNK_RECORD_SIZE
    data_offset = _align(toc_size, P2D_ALIGNMENT)
    offsets: list[int] = []
    cursor = data_offset
    for _, _, payload in chunks:
        cursor = _align(cursor, P2D_ALIGNMENT)
        offsets.append(cursor)
        cursor += len(payload)
    file_size = _align(cursor, P2D_ALIGNMENT)

    header = struct.pack(
        "<4sHHIIIIII",
        b"P2D\0",
        P2D_VERSION,
        kind,
        len(chunks),
        P2D_HEADER_SIZE,
        toc_size,
        file_size,
        P2D_ALIGNMENT,
        0,
    )
    assert len(header) == P2D_HEADER_SIZE

    out = bytearray(header)
    chunk_manifest = []
    for index, (chunk_type, memory, payload) in enumerate(chunks):
        out.extend(_p2d_chunk_record(chunk_type, memory, offsets[index], payload))
        chunk_manifest.append(
            {
                "type": chunk_type,
                "memory": memory.strip(),
                "offset": offsets[index],
                "size": len(payload),
                "crc32": _p2d_crc(payload),
            }
        )

    if len(out) > data_offset:
        raise ValueError(f"{path.name}: chunk table exceeds first sector")
    out.extend(b"\0" * (data_offset - len(out)))
    for index, (_, _, payload) in enumerate(chunks):
        if len(out) < offsets[index]:
            out.extend(b"\0" * (offsets[index] - len(out)))
        out.extend(payload)
    if len(out) < file_size:
        out.extend(b"\0" * (file_size - len(out)))

    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(bytes(out))
    return {
        "path": path.name,
        "kind": "common" if kind == P2D_KIND_COMMON else "level",
        "size_bytes": file_size,
        "chunk_count": len(chunks),
        "chunks": chunk_manifest,
    }


def _c_array_u32(name: str, values: list[int]) -> str:
    lines = [f"const uint32_t {name}[{len(values)}] = {{"]
    for i in range(0, len(values), 8):
        chunk = values[i:i + 8]
        lines.append("    " + ", ".join(f"0x{value:08X}u" for value in chunk) + ",")
    lines.append("};")
    return "\n".join(lines)


def _emit_ps1_sprite_header(path: Path, atlas: dict[str, object]) -> None:
    text = f"""#ifndef P3_PS1_SPRITE_ASSETS_H
#define P3_PS1_SPRITE_ASSETS_H

#include <stdint.h>

#define P3_PS1_SPRITE_TEXTURE_X {atlas["texture_vram_x"]}
#define P3_PS1_SPRITE_TEXTURE_Y {atlas["texture_vram_y"]}
#define P3_PS1_SPRITE_ATLAS_W_PIXELS {atlas["atlas_width_pixels"]}
#define P3_PS1_SPRITE_ATLAS_W_WORDS {atlas["atlas_width_words"]}
#define P3_PS1_SPRITE_ATLAS_H {atlas["atlas_height_pixels"]}
#define P3_PS1_SPRITE_CLUT_X {atlas["clut_vram_x"]}
#define P3_PS1_SPRITE_CLUT_Y {atlas["clut_vram_y"]}
#define P3_PS1_SPRITE_COUNT {len(atlas["sprites"])}
#define P3_PS1_SPRITE_FRAME_COUNT {len(atlas["frames"])}
#define P3_PS1_SPRITE_ATLAS_U32_COUNT {len(_pack_u16_to_u32(atlas["atlas_words_16"]))}
#define P3_PS1_SPRITE_CLUT_U32_COUNT {len(_pack_u16_to_u32(atlas["clut_words_16"]))}

typedef struct P3Ps1SpriteFrame {{
    uint8_t u;
    uint8_t v;
    uint8_t w;
    uint8_t h;
}} P3Ps1SpriteFrame;

typedef struct P3Ps1SpriteAsset {{
    const char *id;
    uint16_t clut_x;
    uint16_t clut_y;
    uint16_t frame_start;
    uint16_t frame_count;
}} P3Ps1SpriteAsset;

extern const uint32_t p3_ps1_sprite_atlas_words[P3_PS1_SPRITE_ATLAS_U32_COUNT];
extern const uint32_t p3_ps1_sprite_clut_words[P3_PS1_SPRITE_CLUT_U32_COUNT];
extern const P3Ps1SpriteFrame p3_ps1_sprite_frames[P3_PS1_SPRITE_FRAME_COUNT];
extern const P3Ps1SpriteAsset p3_ps1_sprite_assets[P3_PS1_SPRITE_COUNT];

const P3Ps1SpriteAsset *p3_ps1_sprite_asset_find(const char *id);

#endif
"""
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8")


def _emit_ps1_sprite_c(path: Path, header_path: Path, atlas: dict[str, object]) -> None:
    atlas_u32 = _pack_u16_to_u32(atlas["atlas_words_16"])  # type: ignore[arg-type]
    clut_u32 = _pack_u16_to_u32(atlas["clut_words_16"])  # type: ignore[arg-type]
    header_name = header_path.name
    lines = [
        f'#include "{header_name}"',
        "",
        "#include <string.h>",
        "",
        _c_array_u32("p3_ps1_sprite_atlas_words", atlas_u32),
        "",
        _c_array_u32("p3_ps1_sprite_clut_words", clut_u32),
        "",
        f"const P3Ps1SpriteFrame p3_ps1_sprite_frames[{len(atlas['frames'])}] = {{",
    ]
    for frame in atlas["frames"]:  # type: ignore[index]
        lines.append(f"    {{{frame['u']}, {frame['v']}, {frame['w']}, {frame['h']}}},")
    lines.extend(["};", "", f"const P3Ps1SpriteAsset p3_ps1_sprite_assets[{len(atlas['sprites'])}] = {{"])
    for sprite in atlas["sprites"]:  # type: ignore[index]
        lines.append(
            f'    {{"{sprite["id"]}", {sprite["clut_x"]}, {sprite["clut_y"]}, '
            f'{sprite["frame_start"]}, {sprite["frame_count"]}}},'
        )
    lines.extend(
        [
            "};",
            "",
            "const P3Ps1SpriteAsset *p3_ps1_sprite_asset_find(const char *id)",
            "{",
            "    if (id == 0) {",
            "        return 0;",
            "    }",
            "    for (uint32_t i = 0u; i < P3_PS1_SPRITE_COUNT; i++) {",
            "        if (strcmp(p3_ps1_sprite_assets[i].id, id) == 0) {",
            "            return &p3_ps1_sprite_assets[i];",
            "        }",
            "    }",
            "    return 0;",
            "}",
            "",
        ]
    )
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text("\n".join(lines), encoding="utf-8")


def export_scamper_ps1_sprites(
    scamper_root: Path,
    sprite_ids: list[str],
    scale: int,
    c_out: Path,
    h_out: Path,
    manifest_out: Path,
) -> dict[str, object]:
    pack = export_scamper_sprite_pack(scamper_root, sprite_ids)
    atlas = _pack_ps1_sprite_atlas(pack, scale)
    atlas_bytes = len(atlas["atlas_words_16"]) * 2
    clut_bytes = len(atlas["clut_words_16"]) * 2
    manifest = {
        "format": "pspsps-ps1-sprite-assets-v1",
        "scale": scale,
        "source_format": pack["format"],
        "texture_vram": {
            "x": atlas["texture_vram_x"],
            "y": atlas["texture_vram_y"],
            "w_words": atlas["atlas_width_words"],
            "w_pixels": atlas["atlas_width_pixels"],
            "h": atlas["atlas_height_pixels"],
        },
        "clut_vram": {
            "x": atlas["clut_vram_x"],
            "y": atlas["clut_vram_y"],
            "w": MAX_4BPP_COLORS,
            "h": len(atlas["sprites"]),
        },
        "budgets": {
            "max_atlas_height": 256,
            "max_vram_bytes": 65536,
            "max_frames": 128,
            "max_sprites": 16,
        },
        "stats": {
            "sprites": len(atlas["sprites"]),
            "frames": len(atlas["frames"]),
            "atlas_bytes": atlas_bytes,
            "clut_bytes": clut_bytes,
            "vram_bytes": atlas_bytes + clut_bytes,
        },
        "sprites": [
            {
                "id": sprite["id"],
                "frame_start": sprite["frame_start"],
                "frame_count": sprite["frame_count"],
                "clut_x": sprite["clut_x"],
                "clut_y": sprite["clut_y"],
                "width": sprite["width"],
                "height": sprite["height"],
            }
            for sprite in atlas["sprites"]  # type: ignore[index]
        ],
    }

    if manifest["stats"]["vram_bytes"] > manifest["budgets"]["max_vram_bytes"]:  # type: ignore[index]
        raise ValueError("PS1 sprite VRAM budget exceeded")
    if manifest["stats"]["frames"] > manifest["budgets"]["max_frames"]:  # type: ignore[index]
        raise ValueError("PS1 sprite frame budget exceeded")

    _emit_ps1_sprite_header(h_out, atlas)
    _emit_ps1_sprite_c(c_out, h_out, atlas)
    write_json(manifest, str(manifest_out))
    return manifest


def export_p2d_bundles(
    scamper_root: Path,
    level_path: str,
    sprite_ids: list[str],
    scale: int,
    out_dir: Path,
    manifest_out: Path,
) -> dict[str, object]:
    pack = export_scamper_sprite_pack(scamper_root, sprite_ids)
    atlas = _pack_ps1_sprite_atlas(pack, scale)
    level_doc = export_scamper_level(scamper_root, level_path)
    level = level_doc["level"]  # type: ignore[index]
    tiles = level["tiles"]  # type: ignore[index]
    entities = level["entities"]  # type: ignore[index]
    tile_kind_names, tile_kind_indices = _first_seen_indices([str(tile["kind"]) for tile in tiles])
    entity_kind_names, entity_kind_indices = _first_seen_indices([str(entity["kind"]) for entity in entities])
    prop_payload, prop_key_names, prop_value_names = _level_props_payload(level_doc)
    tile_cells = sum(int(tile["len"]) for tile in tiles)

    common_chunks = [
        ("SPAT", "VRAM", _bytes_u16(atlas["atlas_words_16"])),  # type: ignore[arg-type]
        ("SPCL", "VRAM", _bytes_u16(atlas["clut_words_16"])),  # type: ignore[arg-type]
        ("SPFR", "MAIN", _sprite_frames_payload(atlas)),
        ("SPAS", "MAIN", _sprite_assets_payload(atlas)),
    ]
    level_chunks = [
        ("LVHD", "MAIN", _level_header_payload(level_doc, tile_cells)),
        ("LTYP", "MAIN", _string_table_payload(tile_kind_names)),
        ("ETYP", "MAIN", _string_table_payload(entity_kind_names)),
        ("LVTL", "MAIN", _level_tiles_payload(level_doc, tile_kind_indices)),
        ("LENT", "MAIN", _level_entities_payload(level_doc, entity_kind_indices)),
        ("LCHK", "MAIN", _level_checkpoints_payload(level_doc)),
        ("EPRP", "MAIN", prop_payload),
        ("PKEY", "MAIN", _string_table_payload(prop_key_names)),
        ("PVAL", "MAIN", _string_table_payload(prop_value_names)),
    ]

    out_dir.mkdir(parents=True, exist_ok=True)
    common = _write_p2d(out_dir / "COMMON.P2D", P2D_KIND_COMMON, common_chunks)
    level_bundle = _write_p2d(out_dir / "LEVEL001.P2D", P2D_KIND_LEVEL, level_chunks)
    manifest = {
        "format": "pspsps-p2d-bundles-v1",
        "alignment": P2D_ALIGNMENT,
        "budgets": {
            "max_common_bytes": 65536,
            "max_level_bytes": 32768,
            "max_chunks_per_bundle": 16,
            "max_sprite_vram_bytes": 65536,
            "max_level_tile_spans": level_doc["budgets"]["max_tile_spans"],  # type: ignore[index]
            "max_level_entities": level_doc["budgets"]["max_entities"],  # type: ignore[index]
        },
        "stats": {
            "sprites": len(atlas["sprites"]),
            "sprite_frames": len(atlas["frames"]),
            "sprite_vram_bytes": len(atlas["atlas_words_16"]) * 2 + len(atlas["clut_words_16"]) * 2,
            "level_tile_spans": len(tiles),
            "level_tile_cells": tile_cells,
            "level_entities": len(entities),
            "level_checkpoints": len(level["checkpoints"]),  # type: ignore[index]
        },
        "bundles": [common, level_bundle],
    }

    if common["size_bytes"] > manifest["budgets"]["max_common_bytes"]:  # type: ignore[index]
        raise ValueError("COMMON.P2D exceeds budget")
    if level_bundle["size_bytes"] > manifest["budgets"]["max_level_bytes"]:  # type: ignore[index]
        raise ValueError("LEVEL001.P2D exceeds budget")
    for bundle in manifest["bundles"]:  # type: ignore[index]
        if bundle["chunk_count"] > manifest["budgets"]["max_chunks_per_bundle"]:  # type: ignore[index]
            raise ValueError(f"{bundle['path']} has too many chunks")
    if manifest["stats"]["sprite_vram_bytes"] > manifest["budgets"]["max_sprite_vram_bytes"]:  # type: ignore[index]
        raise ValueError("P2D sprite VRAM budget exceeded")
    if manifest["stats"]["level_tile_spans"] > manifest["budgets"]["max_level_tile_spans"]:  # type: ignore[index]
        raise ValueError("P2D level tile span budget exceeded")
    if manifest["stats"]["level_entities"] > manifest["budgets"]["max_level_entities"]:  # type: ignore[index]
        raise ValueError("P2D level entity budget exceeded")

    write_json(manifest, str(manifest_out))
    return manifest


def _sample_symbol(sample_id: str) -> str:
    return "p3_ps1_audio_sample_" + re.sub(r"[^A-Za-z0-9_]", "_", sample_id)


def _resident_sfx_encoded_path(source: Path, encoded_file: object, sample_id: str) -> tuple[Path, str]:
    if not isinstance(encoded_file, str) or not encoded_file:
        raise ValueError(f"{sample_id}: encoded_file must be a non-empty relative path")

    relative = Path(encoded_file)
    if relative.is_absolute():
        raise ValueError(f"{sample_id}: encoded_file must be relative to the source spec")

    source_dir = source.parent.resolve()
    encoded_path = (source_dir / relative).resolve()
    try:
        encoded_path.relative_to(source_dir)
    except ValueError as exc:
        raise ValueError(f"{sample_id}: encoded_file escapes the source directory") from exc
    if not encoded_path.is_file():
        raise ValueError(f"{sample_id}: encoded_file does not exist: {encoded_file}")
    return encoded_path, relative.as_posix()


def _validate_resident_sfx_payload(sample_id: str, payload: bytes) -> tuple[int, int]:
    reset_block = bytes(16)
    terminal_block = bytes((0x00, 0x05)) + bytes(14)

    if not payload:
        raise ValueError(f"{sample_id}: encoded sample is empty")
    if len(payload) > 0xFFFFFFFF:
        raise ValueError(f"{sample_id}: encoded sample exceeds uint32 byte count")
    if len(payload) % RESIDENT_SFX_ALIGNMENT != 0:
        raise ValueError(
            f"{sample_id}: encoded sample size {len(payload)} is not "
            f"{RESIDENT_SFX_ALIGNMENT}-byte aligned"
        )
    if payload[:16] != reset_block:
        raise ValueError(f"{sample_id}: encoded sample must start with a zero reset block")

    terminal_offsets = [
        offset
        for offset in range(16, len(payload), 16)
        if payload[offset:offset + 16] == terminal_block
    ]
    if len(terminal_offsets) != 1:
        raise ValueError(
            f"{sample_id}: encoded sample must contain exactly one terminal trap block (flags 0x05)"
        )

    terminal_offset = terminal_offsets[0]
    for offset in range(16, terminal_offset, 16):
        if payload[offset + 1] != 0:
            raise ValueError(
                f"{sample_id}: program block at byte {offset} has non-zero flags "
                f"0x{payload[offset + 1]:02x}"
            )
    if any(payload[terminal_offset + 16:]):
        raise ValueError(f"{sample_id}: terminal trap block must be followed only by zero padding")

    program_blocks = terminal_offset // 16 - 1
    if program_blocks <= 0:
        raise ValueError(f"{sample_id}: encoded sample must contain at least one program block")
    return terminal_offset, program_blocks * 28


def _load_resident_sfx_samples(source: Path) -> list[dict[str, object]]:
    doc = json.loads(source.read_text(encoding="utf-8"))
    if doc.get("format") != RESIDENT_SFX_SOURCE_FORMAT:
        raise ValueError("resident SFX source format mismatch")
    entries = doc.get("samples")
    if not isinstance(entries, list):
        raise ValueError("resident SFX source must contain a samples list")

    by_id: dict[str, dict[str, object]] = {}
    for raw in entries:
        if not isinstance(raw, dict):
            raise ValueError("resident SFX sample entries must be objects")
        sample_id = str(raw.get("id", ""))
        if sample_id in by_id:
            raise ValueError(f"duplicate resident SFX id: {sample_id}")
        by_id[sample_id] = raw

    missing = [sample_id for sample_id in RESIDENT_SFX_IDS if sample_id not in by_id]
    extra = [sample_id for sample_id in by_id if sample_id not in RESIDENT_SFX_IDS]
    if missing or extra:
        raise ValueError(f"resident SFX id mismatch: missing={missing} extra={extra}")

    samples: list[dict[str, object]] = []
    for slot, sample_id in enumerate(RESIDENT_SFX_IDS):
        raw = by_id[sample_id]
        sample_rate = int(raw.get("sample_rate", 0))
        if sample_rate < 4000 or sample_rate > 44100:
            raise ValueError(f"{sample_id}: invalid sample rate {sample_rate}")

        encoded_path, encoded_file = _resident_sfx_encoded_path(
            source, raw.get("encoded_file"), sample_id
        )
        payload = encoded_path.read_bytes()
        terminal_offset, program_samples = _validate_resident_sfx_payload(sample_id, payload)

        expected_sha256 = raw.get("sha256")
        if not isinstance(expected_sha256, str) or re.fullmatch(r"[0-9a-f]{64}", expected_sha256) is None:
            raise ValueError(f"{sample_id}: sha256 must be 64 lowercase hexadecimal characters")
        actual_sha256 = hashlib.sha256(payload).hexdigest()
        if actual_sha256 != expected_sha256:
            raise ValueError(
                f"{sample_id}: sha256 mismatch: expected {expected_sha256}, got {actual_sha256}"
            )

        words = list(struct.unpack(f"<{len(payload) // 4}I", payload))

        samples.append(
            {
                "id": sample_id,
                "slot": slot,
                "sample_rate": sample_rate,
                "encoded_file": encoded_file,
                "sha256": actual_sha256,
                "words": words,
                "byte_count": len(payload),
                "crc32": _p2d_crc(payload),
                "terminal_block_offset": terminal_offset,
                "program_samples": program_samples,
            }
        )
    return samples


def _emit_resident_sfx_header(path: Path, bank_bytes: int) -> None:
    text = f"""#ifndef P3_PS1_AUDIO_BANK_H
#define P3_PS1_AUDIO_BANK_H

#include "p3_audio.h"

#include <stdint.h>

#define P3_PS1_AUDIO_BANK_FORMAT "{RESIDENT_SFX_BANK_FORMAT}"
#define P3_PS1_AUDIO_BANK_SLOT_COUNT {len(RESIDENT_SFX_IDS)}u
#define P3_PS1_AUDIO_BANK_BYTES {bank_bytes}u
#define P3_PS1_AUDIO_BANK_MAX_BYTES {RESIDENT_SFX_BUDGET_BYTES}u

typedef struct P3Ps1AudioResidentSample {{
    const uint32_t *words;
    const char *id;
    uint32_t byte_count;
    uint32_t sample_rate;
}} P3Ps1AudioResidentSample;

extern const P3Ps1AudioResidentSample p3_ps1_audio_resident_bank[P3_AUDIO_SFX_SLOT_COUNT];

#endif
"""
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8")


def _emit_resident_sfx_c(path: Path, header_path: Path, samples: list[dict[str, object]]) -> None:
    header_name = header_path.name
    lines = [
        f'#include "{header_name}"',
        "",
        "typedef char P3Ps1AudioBankSlotCountCheck[",
        "    (P3_PS1_AUDIO_BANK_SLOT_COUNT == P3_AUDIO_SFX_SLOT_COUNT) ? 1 : -1",
        "];",
        "",
    ]
    for sample in samples:
        words = sample["words"]  # type: ignore[assignment]
        symbol = _sample_symbol(str(sample["id"]))
        lines.append(_c_array_u32(symbol, words))
        lines.append(
            f"typedef char {symbol}_size_check["
            f"(sizeof({symbol}) == {sample['byte_count']}u) ? 1 : -1];"
        )
        lines.append("")

    size_expression = " +\n        ".join(
        f"sizeof({_sample_symbol(str(sample['id']))})" for sample in samples
    )
    lines.extend(
        [
            "typedef char P3Ps1AudioBankByteCountCheck[",
            f"    ({size_expression} == P3_PS1_AUDIO_BANK_BYTES) ? 1 : -1",
            "];",
            "",
        ]
    )
    lines.append("const P3Ps1AudioResidentSample p3_ps1_audio_resident_bank[P3_AUDIO_SFX_SLOT_COUNT] = {")
    for sample in samples:
        sample_id = str(sample["id"])
        slot_name = f"P3_AUDIO_SFX_SLOT_{sample_id.upper()}"
        lines.append(
            f'    [{slot_name}] = {{{_sample_symbol(sample_id)}, "{sample_id}", '
            f'{sample["byte_count"]}u, {sample["sample_rate"]}u}},'
        )
    lines.extend(["};", ""])
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text("\n".join(lines), encoding="utf-8")


def export_resident_sfx_bank(source: Path, c_out: Path, h_out: Path, manifest_out: Path) -> dict[str, object]:
    samples = _load_resident_sfx_samples(source)
    bank_bytes = sum(int(sample["byte_count"]) for sample in samples)
    manifest = {
        "format": RESIDENT_SFX_BANK_FORMAT,
        "source_format": RESIDENT_SFX_SOURCE_FORMAT,
        "alignment": RESIDENT_SFX_ALIGNMENT,
        "budgets": {
            "max_bank_bytes": RESIDENT_SFX_BUDGET_BYTES,
            "max_slots": len(RESIDENT_SFX_IDS),
        },
        "stats": {
            "slots": len(samples),
            "bank_bytes": bank_bytes,
        },
        "samples": [
            {
                "id": str(sample["id"]),
                "slot": int(sample["slot"]),
                "sample_rate": int(sample["sample_rate"]),
                "byte_count": int(sample["byte_count"]),
                "crc32": int(sample["crc32"]),
                "sha256": str(sample["sha256"]),
                "encoded_file": str(sample["encoded_file"]),
                "terminal_block_offset": int(sample["terminal_block_offset"]),
                "program_samples": int(sample["program_samples"]),
            }
            for sample in samples
        ],
    }

    if bank_bytes <= 0 or bank_bytes > RESIDENT_SFX_BUDGET_BYTES:
        raise ValueError("resident SFX bank exceeds 64 KiB budget")
    if bank_bytes % RESIDENT_SFX_ALIGNMENT != 0:
        raise ValueError("resident SFX bank is not SPU DMA aligned")

    _emit_resident_sfx_header(h_out, bank_bytes)
    _emit_resident_sfx_c(c_out, h_out, samples)
    write_json(manifest, str(manifest_out))
    return manifest


def write_json(data: object, out_path: str) -> None:
    text = json.dumps(data, indent=2, sort_keys=True) + "\n"
    if out_path == "-":
        sys.stdout.write(text)
    else:
        Path(out_path).write_text(text, encoding="utf-8")


def main(argv: list[str]) -> int:
    parser = build_parser()
    args = parser.parse_args(argv)

    if args.version:
        print("assetc 0.1.0")
        return 0

    if args.command in (None, "help"):
        parser.print_help()
        return 0

    if args.command == "scamper-sprites":
        data = export_scamper_sprites(Path(args.scamper_root))
        write_json(data, args.out)
        return 0

    if args.command == "scamper-sprite-pack":
        sprite_ids = [item.strip() for item in args.sprites.split(",") if item.strip()]
        data = export_scamper_sprite_pack(Path(args.scamper_root), sprite_ids)
        write_json(data, args.out)
        return 0

    if args.command == "scamper-level":
        data = export_scamper_level(Path(args.scamper_root), args.level)
        write_json(data, args.out)
        return 0

    if args.command == "scamper-ps1-sprites":
        sprite_ids = [item.strip() for item in args.sprites.split(",") if item.strip()]
        export_scamper_ps1_sprites(
            Path(args.scamper_root),
            sprite_ids,
            args.scale,
            Path(args.c_out),
            Path(args.h_out),
            Path(args.manifest_out),
        )
        return 0

    if args.command == "p2d-bundles":
        sprite_ids = [item.strip() for item in args.sprites.split(",") if item.strip()]
        export_p2d_bundles(
            Path(args.scamper_root),
            args.level,
            sprite_ids,
            args.scale,
            Path(args.out_dir),
            Path(args.manifest_out),
        )
        return 0

    if args.command == "resident-sfx-bank":
        export_resident_sfx_bank(
            Path(args.source),
            Path(args.c_out),
            Path(args.h_out),
            Path(args.manifest_out),
        )
        return 0

    parser.error(f"unknown command: {args.command}")
    return 2


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
