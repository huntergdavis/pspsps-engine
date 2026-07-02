#!/usr/bin/env python3
"""pspsps offline asset compiler scaffold."""

from __future__ import annotations

import argparse
import json
import re
import sys
from pathlib import Path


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

    parser.error(f"unknown command: {args.command}")
    return 2


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
