#!/usr/bin/env python3
"""Reconstruct reviewed 16x16 rooftop tiles from imperfect generated sheets.

This is an explicit authoring step, not part of a normal build. Crop rectangles
were reviewed at source resolution to exclude baked labels, dividers, blank
presentation space, and sparkle marks. Only output row zero of the four roof
tiles is normalized for a stable walkable edge; all other output pixels stay
derived from the selected source art.
"""

from hashlib import sha256
import json
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageOps


TILE_NAMES = (
    "left_roof", "roof_a", "roof_b", "right_roof",
    "facade_a", "window", "service", "facade_b",
)
ERAS = (
    {
        "name": "1950s",
        "source": "assets/raw/rooftops/masters/rooftops_1950s.png",
        "size": (2048, 2048),
        "colors": 4,
        "surface_target": (80, 80, 80),
        "rois": (
            (16, 508, 432, 432), (552, 508, 432, 432),
            (1064, 508, 432, 432), (1600, 508, 432, 432),
            (48, 1040, 416, 416), (560, 1040, 416, 416),
            (1056, 1040, 416, 416), (1584, 1040, 416, 416),
        ),
    },
    {
        "name": "1980s",
        "source": "assets/raw/rooftops/masters/rooftops_1980s.png",
        "size": (2912, 1440),
        "colors": 12,
        "surface_target": (20, 28, 72),
        "rois": (
            (112, 133, 500, 500), (842, 133, 500, 500),
            (1570, 133, 500, 500), (2300, 133, 500, 500),
            (64, 744, 600, 600), (792, 744, 600, 600),
            (1520, 744, 600, 600), (2188, 790, 230, 230),
        ),
    },
    {
        "name": "2000s",
        "source": "assets/raw/rooftops/masters/rooftops_2000s.png",
        "size": (2912, 1440),
        "colors": 15,
        "surface_target": (28, 36, 60),
        "rois": (
            (42, 96, 448, 448), (768, 96, 448, 448),
            (1596, 96, 448, 448), (2412, 96, 448, 448),
            (140, 816, 448, 448), (868, 816, 448, 448),
            (1596, 816, 448, 448), (2192, 816, 448, 448),
        ),
    },
    {
        "name": "modern",
        "source": "assets/raw/rooftops/masters/rooftops_modern.png",
        "size": (2912, 1440),
        "colors": 15,
        "surface_target": (32, 32, 32),
        "rois": (
            (155, 110, 448, 448), (840, 82, 448, 448),
            (1596, 84, 448, 448), (2332, 110, 448, 448),
            (140, 724, 448, 448), (868, 724, 448, 448),
            (1596, 724, 448, 448), (2324, 724, 448, 448),
        ),
    },
)
OUT_DIR = Path("assets/raw/rooftops/reviewed")
MANIFEST = OUT_DIR / "review_manifest.json"
QA_DIR = Path("build-assets/rooftops")
TILE_SIZE = 16


def file_sha(path: Path) -> str:
    return sha256(path.read_bytes()).hexdigest()


def snap_rgb5(rgb) -> tuple[int, int, int]:
    values = tuple((int(value) >> 3) << 3 for value in rgb)
    if values == (0, 0, 0):
        return (8, 8, 8)
    return values


def luminance(rgb) -> int:
    return int(rgb[0]) * 30 + int(rgb[1]) * 59 + int(rgb[2]) * 11


def nearest_palette_index(palette, target) -> int:
    return min(
        range(len(palette)),
        key=lambda index: sum(
            (int(palette[index][channel]) - int(target[channel])) ** 2
            for channel in range(3)
        ),
    )


def joint_quantize(images, color_count, grayscale):
    strip = np.concatenate([np.asarray(image.convert("RGB")) for image in images], axis=1)
    if grayscale:
        strip = np.asarray(
            ImageOps.grayscale(Image.fromarray(strip, "RGB")).convert("RGB"),
            dtype=np.uint8,
        )
    quantized = Image.fromarray(strip, "RGB").quantize(
        colors=color_count,
        method=Image.Quantize.MEDIANCUT,
        dither=Image.Dither.NONE,
    )
    raw_indices = np.asarray(quantized, dtype=np.uint8)
    raw_palette = np.asarray(
        quantized.getpalette()[:color_count * 3], dtype=np.uint8
    ).reshape(-1, 3)

    used = sorted(int(value) for value in np.unique(raw_indices))
    palette = []
    raw_to_reviewed = {}
    for raw_index in used:
        color = snap_rgb5(raw_palette[raw_index])
        if color not in palette:
            palette.append(color)
        raw_to_reviewed[raw_index] = palette.index(color)

    remapped = np.zeros_like(raw_indices)
    for raw_index, reviewed_index in raw_to_reviewed.items():
        remapped[raw_indices == raw_index] = reviewed_index
    tiles = [remapped[:, index * TILE_SIZE:(index + 1) * TILE_SIZE].copy()
             for index in range(len(images))]
    return tiles, palette


def normalize_collision_rows(tiles, surface_index):
    before = [tile.copy() for tile in tiles]

    # All walkable collision surfaces are output row zero. A single shared
    # palette color makes that edge stable even when the source used perspective.
    for index in range(4):
        tiles[index][0, :] = surface_index

    masks = [tile != original for tile, original in zip(tiles, before)]
    return masks


def facade_tile_index(world_column, row):
    """Mirror the runtime's sparse accents and broad facade material runs."""
    selector = (world_column * 13 + row * 7) % 29
    if selector == 0:
        return 5
    if selector == 1:
        return 6
    return 7 if (world_column // 6) & 1 else 4


def render_tiles_preview(era_tiles):
    scale = 16
    label_h = 18
    cell_w = TILE_SIZE * scale
    cell_h = TILE_SIZE * scale + label_h
    canvas = Image.new("RGB", (cell_w * 8, cell_h * len(ERAS)), (28, 30, 34))
    draw = ImageDraw.Draw(canvas)
    font = ImageFont.load_default()
    for era_index, (era, tiles) in enumerate(zip(ERAS, era_tiles)):
        for tile_index, tile in enumerate(tiles):
            image = tile.resize((cell_w, cell_w), Image.Resampling.NEAREST)
            x = tile_index * cell_w
            y = era_index * cell_h
            canvas.paste(image, (x, y))
            draw.text((x + 3, y + cell_w + 2),
                      f"{era['name']} {TILE_NAMES[tile_index]}", fill=(238, 238, 238), font=font)
    QA_DIR.mkdir(parents=True, exist_ok=True)
    canvas.save(QA_DIR / "tiles.png")


def render_seams_preview(era_tiles):
    scale = 8
    tile_px = TILE_SIZE * scale
    row_h = tile_px * 3
    canvas = Image.new("RGB", (tile_px * 11, row_h * len(ERAS)), (22, 24, 28))
    for era_index, tiles in enumerate(era_tiles):
        top_sequences = ((0, 1, 2, 1, 3), (0, 2, 1, 2, 3))
        base_y = era_index * row_h
        for sequence_index, sequence in enumerate(top_sequences):
            for x_index, tile_index in enumerate(sequence):
                image = tiles[tile_index].resize((tile_px, tile_px), Image.Resampling.NEAREST)
                canvas.paste(image, (x_index * tile_px, base_y + sequence_index * tile_px))
        for row in range(3):
            for column in range(6):
                tile_index = facade_tile_index(column, row)
                image = tiles[tile_index].resize((tile_px, tile_px), Image.Resampling.NEAREST)
                canvas.paste(image, ((5 + column) * tile_px, base_y + row * tile_px))
    canvas.save(QA_DIR / "seams.png")


def render_collision_preview(era_tiles):
    scale = 8
    tile_px = TILE_SIZE * scale
    width = tile_px * 8
    era_h = tile_px * 4 + 24
    canvas = Image.new("RGB", (width, era_h * len(ERAS)), (18, 20, 26))
    draw = ImageDraw.Draw(canvas)
    for era_index, (era, tiles) in enumerate(zip(ERAS, era_tiles)):
        base_y = era_index * era_h + 20
        sequence = (0, 1, 2, 1, 2, 1, 2, 3)
        for column, tile_index in enumerate(sequence):
            roof = tiles[tile_index].resize((tile_px, tile_px), Image.Resampling.NEAREST)
            canvas.paste(roof, (column * tile_px, base_y))
            for row in range(1, 4):
                facade_index = facade_tile_index(column, row)
                facade = tiles[facade_index].resize((tile_px, tile_px), Image.Resampling.NEAREST)
                canvas.paste(facade, (column * tile_px, base_y + row * tile_px))
        draw.line((0, base_y - 1, width - 1, base_y - 1), fill=(255, 32, 32), width=1)
        foot_x = width // 2
        draw.rectangle((foot_x - 10, base_y - 8, foot_x + 10, base_y - 2), fill=(255, 255, 255))
        draw.text((4, era_index * era_h + 3), era["name"], fill=(255, 255, 255))
    canvas.save(QA_DIR / "collision.png")


def render_repair_preview(era_tiles, era_masks):
    scale = 16
    tile_px = TILE_SIZE * scale
    canvas = Image.new("RGB", (tile_px * 8, tile_px * len(ERAS)), (22, 24, 28))
    for era_index, (tiles, masks) in enumerate(zip(era_tiles, era_masks)):
        for tile_index, (tile, mask) in enumerate(zip(tiles, masks)):
            image = np.asarray(tile.convert("RGB"), dtype=np.uint8).copy()
            image[mask] = (255, 0, 64)
            image = Image.fromarray(image, "RGB").resize(
                (tile_px, tile_px), Image.Resampling.NEAREST
            )
            canvas.paste(image, (tile_index * tile_px, era_index * tile_px))
    canvas.save(QA_DIR / "seam_heatmap.png")


def main():
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    QA_DIR.mkdir(parents=True, exist_ok=True)
    manifest = {
        "schema": "zoomies-reviewed-rooftops-v1",
        "tile_size": TILE_SIZE,
        "tile_order": list(TILE_NAMES),
        "eras": [],
    }
    preview_tiles = []
    preview_masks = []

    for era in ERAS:
        source_path = Path(era["source"])
        source = Image.open(source_path).convert("RGB")
        if source.size != era["size"]:
            raise SystemExit(f"{source_path}: expected {era['size']}, got {source.size}")

        reduced = []
        for roi in era["rois"]:
            x, y, width, height = roi
            if x < 0 or y < 0 or x + width > source.width or y + height > source.height:
                raise SystemExit(f"{source_path}: out-of-bounds crop {roi}")
            reduced.append(
                source.crop((x, y, x + width, y + height)).resize(
                    (TILE_SIZE, TILE_SIZE), Image.Resampling.LANCZOS
                )
            )

        indices, palette = joint_quantize(
            reduced, era["colors"], era["name"] == "1950s"
        )
        surface_index = nearest_palette_index(palette, era["surface_target"])
        repair_masks = normalize_collision_rows(indices, surface_index)
        era_dir = OUT_DIR / era["name"]
        era_dir.mkdir(parents=True, exist_ok=True)
        tile_entries = []
        output_images = []
        for tile_name, roi, tile_indices, repair_mask in zip(
                TILE_NAMES, era["rois"], indices, repair_masks):
            rgb = np.asarray(palette, dtype=np.uint8)[tile_indices]
            image = Image.fromarray(rgb, "RGB")
            path = era_dir / f"{tile_name}.png"
            image.save(path)
            output_images.append(image)
            tile_entries.append({
                "name": tile_name,
                "source_roi": list(roi),
                "source_surface_y": roi[1] if tile_name.endswith("roof") or tile_name.startswith("roof_") else None,
                "collision_row": 0 if tile_name.endswith("roof") or tile_name.startswith("roof_") else None,
                "repair_pixels": int(np.count_nonzero(repair_mask)),
                "repair_coordinates": [
                    [int(x), int(y)] for y, x in np.argwhere(repair_mask)
                ],
                "sha256": file_sha(path),
            })

        manifest["eras"].append({
            "name": era["name"],
            "source": era["source"],
            "source_sha256": file_sha(source_path),
            "source_size": list(source.size),
            "palette_cap": era["colors"],
            "palette": [list(color) for color in palette],
            "surface_palette_index": surface_index,
            "surface_policy": "reviewed source coping at ROI top normalized to output row 0",
            "tiles": tile_entries,
        })
        preview_tiles.append(output_images)
        preview_masks.append(repair_masks)
        print(
            f"{era['name']}: {len(palette)} colors, "
            f"{sum(entry['repair_pixels'] for entry in tile_entries)} collision-row pixels normalized"
        )

    MANIFEST.write_text(json.dumps(manifest, indent=2) + "\n", encoding="ascii")
    render_tiles_preview(preview_tiles)
    render_seams_preview(preview_tiles)
    render_collision_preview(preview_tiles)
    render_repair_preview(preview_tiles, preview_masks)
    print(f"wrote {MANIFEST}")
    print(f"wrote QA previews to {QA_DIR}")


if __name__ == "__main__":
    main()
