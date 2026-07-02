#!/usr/bin/env python3
"""pspsps offline asset compiler scaffold."""

from __future__ import annotations

import argparse
import ast
import json
import re
import sys
from pathlib import Path

INITIAL_SPRITES = ("munchii", "prickle", "steak", "swooper")
MAX_4BPP_COLORS = 16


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
        default=",".join(INITIAL_SPRITES),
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
    for frame_match in re.finditer(r"&\s*\[(.*?)\]", body, re.DOTALL):
        rows = _parse_rust_strings(frame_match.group(1))
        if rows:
            frames.append(rows)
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

    if func_name == "prickle_rgb":
        if glyph == "o":
            return (18, 14, 22)
        if glyph in "^/\\":
            return (198, 90, 178)
        return (122, 60, 120)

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

    parser.error(f"unknown command: {args.command}")
    return 2


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
