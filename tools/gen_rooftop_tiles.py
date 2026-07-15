#!/usr/bin/env python3
"""Validate and pack reviewed rooftop tiles into one resident PS1 atlas."""

from hashlib import sha256
import json
from pathlib import Path

import numpy as np
from PIL import Image

from reconstruct_rooftop_tiles import (
    render_collision_preview,
    render_repair_preview,
    render_seams_preview,
    render_tiles_preview,
)


ERA_NAMES = ("1950s", "1980s", "2000s", "modern")
PALETTE_CAPS = (4, 12, 15, 15)
TILE_NAMES = (
    "left_roof", "roof_a", "roof_b", "right_roof",
    "facade_a", "window", "service", "facade_b",
)
RUNTIME_ROOF_JOINS = (
    (0, 1), (0, 2),
    (1, 1), (1, 2),
    (2, 1), (2, 2),
    (1, 3), (2, 3),
)
REVIEW_DIR = Path("assets/raw/rooftops/reviewed")
MANIFEST_PATH = REVIEW_DIR / "review_manifest.json"
OUT = Path("src/ps1/generated/p3_ps1_rooftop_assets.h")
PACKED_MANIFEST = Path("build-assets/rooftops/packed_manifest.json")
TILE_SIZE = 16
ATLAS_WIDTH = 64
ATLAS_HEIGHT = 128
ATLAS_U = 128


def file_sha(path: Path) -> str:
    return sha256(path.read_bytes()).hexdigest()


def rgb15(rgb) -> int:
    r, g, b = (int(value) for value in rgb)
    value = (r >> 3) | ((g >> 3) << 5) | ((b >> 3) << 10)
    if value == 0:
        raise SystemExit(f"opaque rooftop color maps to transparent BGR555: {rgb}")
    return value


def validate_connectors(tiles, era_name):
    surface = tiles[0][0, :]
    for tile_index in range(1, 4):
        if not np.array_equal(tiles[tile_index][0, :], surface):
            raise SystemExit(f"{era_name}: roof collision rows differ")

    for left_index, right_index in RUNTIME_ROOF_JOINS:
        if not np.array_equal(
                tiles[left_index][:, -1], tiles[right_index][:, 0]):
            raise SystemExit(
                f"{era_name}: roof connector differs for "
                f"{TILE_NAMES[left_index]} -> {TILE_NAMES[right_index]}"
            )

    facade_indices = range(4, len(TILE_NAMES))
    for first_index in facade_indices:
        for second_index in facade_indices:
            if not np.array_equal(
                    tiles[first_index][:, -1], tiles[second_index][:, 0]):
                raise SystemExit(
                    f"{era_name}: horizontal facade connector differs for "
                    f"{TILE_NAMES[first_index]} -> {TILE_NAMES[second_index]}"
                )
            if not np.array_equal(
                    tiles[first_index][-1, :], tiles[second_index][0, :]):
                raise SystemExit(
                    f"{era_name}: vertical facade connector differs for "
                    f"{TILE_NAMES[first_index]} -> {TILE_NAMES[second_index]}"
                )


def unpack_4bpp(words: np.ndarray) -> np.ndarray:
    unpacked = np.empty(words.size * 4, dtype=np.uint8)
    unpacked[0::4] = words & 0x0F
    unpacked[1::4] = (words >> 4) & 0x0F
    unpacked[2::4] = (words >> 8) & 0x0F
    unpacked[3::4] = (words >> 12) & 0x0F
    return unpacked.reshape(ATLAS_HEIGHT, ATLAS_WIDTH)


def write_header(atlas: np.ndarray, cluts, uv_table):
    packed = atlas.reshape(ATLAS_HEIGHT, ATLAS_WIDTH // 4, 4).astype(np.uint16)
    words = (
        packed[..., 0]
        | (packed[..., 1] << 4)
        | (packed[..., 2] << 8)
        | (packed[..., 3] << 12)
    ).reshape(-1)
    if not np.array_equal(unpack_4bpp(words), atlas):
        raise SystemExit("rooftop 4bpp round-trip failed")

    lines = [
        "#ifndef P3_PS1_ROOFTOP_ASSETS_H",
        "#define P3_PS1_ROOFTOP_ASSETS_H",
        "",
        "/* Generated from committed reviewed 16x16 pixels by",
        " * tools/gen_rooftop_tiles.py. Do not hand-edit. */",
        "",
        "#include <stdint.h>",
        "",
        f"#define P3_PS1_ROOFTOP_STYLE_COUNT {len(ERA_NAMES)}u",
        f"#define P3_PS1_ROOFTOP_TILE_COUNT {len(TILE_NAMES)}u",
        f"#define P3_PS1_ROOFTOP_TILE_W {TILE_SIZE}u",
        f"#define P3_PS1_ROOFTOP_TILE_H {TILE_SIZE}u",
        f"#define P3_PS1_ROOFTOP_ATLAS_W {ATLAS_WIDTH}u",
        f"#define P3_PS1_ROOFTOP_ATLAS_H {ATLAS_HEIGHT}u",
        f"#define P3_PS1_ROOFTOP_ATLAS_U {ATLAS_U}u",
        f"#define P3_PS1_ROOFTOP_ATLAS_WORD_COUNT {len(words)}u",
        "",
    ]
    for tile_index, tile_name in enumerate(TILE_NAMES):
        lines.append(f"#define P3_PS1_ROOFTOP_{tile_name.upper()} {tile_index}u")
    lines.extend((
        "",
        "static const uint16_t P3_PS1_ROOFTOP_ATLAS_WORDS[",
        "    P3_PS1_ROOFTOP_ATLAS_WORD_COUNT] __attribute__((aligned(4))) = {",
        "    " + ",".join(str(int(word)) for word in words),
        "};",
        "",
        "static const uint16_t P3_PS1_ROOFTOP_CLUTS[P3_PS1_ROOFTOP_STYLE_COUNT]",
        "    [16] __attribute__((aligned(4))) = {",
    ))
    for clut in cluts:
        lines.append("    { " + ",".join(str(value) for value in clut) + " },")
    lines.extend((
        "};",
        "",
        "static const uint8_t P3_PS1_ROOFTOP_UV[P3_PS1_ROOFTOP_STYLE_COUNT]",
        "    [P3_PS1_ROOFTOP_TILE_COUNT][2] = {",
    ))
    for era_uv in uv_table:
        lines.append("    { " + ", ".join(
            f"{{ {u}u, {v}u }}" for u, v in era_uv
        ) + " },")
    lines.extend(("};", "", "#endif", ""))
    OUT.parent.mkdir(parents=True, exist_ok=True)
    OUT.write_text("\n".join(lines), encoding="ascii")
    return words


def main():
    manifest = json.loads(MANIFEST_PATH.read_text(encoding="ascii"))
    if manifest.get("schema") != "zoomies-reviewed-rooftops-v1":
        raise SystemExit("unexpected rooftop review manifest schema")
    if manifest.get("tile_size") != TILE_SIZE:
        raise SystemExit("unexpected reviewed rooftop tile size")
    if tuple(manifest.get("tile_order", ())) != TILE_NAMES:
        raise SystemExit("unexpected reviewed rooftop tile order")
    era_entries = manifest.get("eras", [])
    if tuple(entry.get("name") for entry in era_entries) != ERA_NAMES:
        raise SystemExit("unexpected reviewed rooftop era order")

    atlas = np.zeros((ATLAS_HEIGHT, ATLAS_WIDTH), dtype=np.uint8)
    all_cluts = []
    uv_table = []
    preview_tiles = []
    preview_masks = []
    packed_eras = []

    for era_index, (era_name, palette_cap, entry) in enumerate(
            zip(ERA_NAMES, PALETTE_CAPS, era_entries)):
        palette = [tuple(int(channel) for channel in color)
                   for color in entry.get("palette", [])]
        if not palette or len(palette) > palette_cap:
            raise SystemExit(f"{era_name}: invalid reviewed palette size")
        for color in palette:
            if len(color) != 3 or any(channel < 0 or channel > 248 or channel % 8 != 0
                                      for channel in color):
                raise SystemExit(f"{era_name}: color is not exact RGB5: {color}")
            rgb15(color)
        if era_name == "1950s" and any(r != g or g != b for r, g, b in palette):
            raise SystemExit("1950s rooftop palette must be grayscale")

        color_to_index = {color: index + 1 for index, color in enumerate(palette)}
        tile_entries = entry.get("tiles", [])
        if tuple(item.get("name") for item in tile_entries) != TILE_NAMES:
            raise SystemExit(f"{era_name}: unexpected tile list")
        era_tiles = []
        era_indices = []
        era_masks = []
        era_uv = []
        hashes = []
        for tile_index, (tile_name, tile_entry) in enumerate(zip(TILE_NAMES, tile_entries)):
            path = REVIEW_DIR / era_name / f"{tile_name}.png"
            if file_sha(path) != tile_entry.get("sha256"):
                raise SystemExit(f"{path}: reviewed hash differs from manifest")
            source_image = Image.open(path)
            if source_image.mode not in ("RGB", "RGBA"):
                raise SystemExit(f"{path}: expected RGB or fully opaque RGBA")
            if source_image.mode == "RGBA":
                alpha = np.asarray(source_image.getchannel("A"), dtype=np.uint8)
                if np.any(alpha != 255):
                    raise SystemExit(f"{path}: rooftop tiles must be fully opaque")
            image = source_image.convert("RGB")
            if image.size != (TILE_SIZE, TILE_SIZE):
                raise SystemExit(f"{path}: expected exact 16x16 tile")
            rgb = np.asarray(image, dtype=np.uint8)
            indices = np.zeros((TILE_SIZE, TILE_SIZE), dtype=np.uint8)
            for y in range(TILE_SIZE):
                for x in range(TILE_SIZE):
                    color = tuple(int(channel) for channel in rgb[y, x])
                    if color not in color_to_index:
                        raise SystemExit(f"{path}: pixel {x},{y} not in reviewed palette")
                    indices[y, x] = color_to_index[color]
            if indices.min() == 0 or indices.max() > 15:
                raise SystemExit(f"{path}: invalid opaque 4bpp indices")
            if tile_index < 4 and tile_entry.get("collision_row") != 0:
                raise SystemExit(f"{path}: roof collision row must be zero")

            atlas_y = era_index * 32 + (tile_index // 4) * TILE_SIZE
            atlas_x = (tile_index % 4) * TILE_SIZE
            atlas[atlas_y:atlas_y + TILE_SIZE,
                  atlas_x:atlas_x + TILE_SIZE] = indices
            era_uv.append((ATLAS_U + atlas_x, atlas_y))
            repair_mask = np.zeros((TILE_SIZE, TILE_SIZE), dtype=bool)
            for coordinate in tile_entry.get("repair_coordinates", []):
                x, y = coordinate
                if not (0 <= x < TILE_SIZE and 0 <= y < TILE_SIZE):
                    raise SystemExit(f"{path}: invalid repair coordinate {coordinate}")
                repair_mask[y, x] = True
            if int(repair_mask.sum()) != tile_entry.get("repair_pixels"):
                raise SystemExit(f"{path}: repair count differs from manifest")
            if np.any(repair_mask[1:, :]):
                raise SystemExit(f"{path}: reviewed repair extends below collision row")
            if tile_entry.get("repair_pixels", 0) > TILE_SIZE:
                raise SystemExit(f"{path}: reviewed repair exceeds one-row budget")
            era_tiles.append(image)
            era_indices.append(indices)
            era_masks.append(repair_mask)
            hashes.append(tile_entry["sha256"])

        validate_connectors(era_indices, era_name)
        clut = [0] + [rgb15(color) for color in palette]
        clut.extend([0] * (16 - len(clut)))
        all_cluts.append(clut)
        uv_table.append(era_uv)
        preview_tiles.append(era_tiles)
        preview_masks.append(era_masks)
        packed_eras.append({
            "name": era_name,
            "colors": len(palette),
            "tile_sha256": hashes,
            "clut": clut,
            "uv": [list(uv) for uv in era_uv],
        })

    if atlas.min() == 0 or atlas.max() > 15:
        raise SystemExit("rooftop atlas contains invalid opaque 4bpp indices")
    words = write_header(atlas, all_cluts, uv_table)
    render_tiles_preview(preview_tiles)
    render_seams_preview(preview_tiles)
    render_collision_preview(preview_tiles)
    render_repair_preview(preview_tiles, preview_masks)

    packed_manifest = {
        "schema": "zoomies-ps1-rooftop-atlas-v1",
        "atlas": {
            "width": ATLAS_WIDTH,
            "height": ATLAS_HEIGHT,
            "bytes": int(words.size * 2),
            "vram_words": {"x": 608, "y": 0, "width": 16, "height": 128},
            "texture_page_words": {"x": 576, "y": 0},
            "clut_words": {"x": 320, "y": 256, "width": 16, "height": 4},
        },
        "eras": packed_eras,
    }
    PACKED_MANIFEST.parent.mkdir(parents=True, exist_ok=True)
    PACKED_MANIFEST.write_text(
        json.dumps(packed_manifest, indent=2) + "\n", encoding="ascii"
    )
    print(f"wrote {OUT} ({words.size * 2 + len(all_cluts) * 32} bytes)")
    print(f"wrote {PACKED_MANIFEST}")


if __name__ == "__main__":
    main()
