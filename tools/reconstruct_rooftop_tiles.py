#!/usr/bin/env python3
"""Author crisp reviewed 16x16 rooftop tiles from imperfect master sheets.

The supplied sheets are presentation paintings rather than usable tile grids:
they contain labels, dividers, perspective, and several buildings per panel.
Shrinking a whole panel to 16x16 produced blur and random fragments. This
explicit authoring step instead reconstructs each architectural motif directly
on the final pixel grid with master-derived RGB5 palettes and exact connectors.
Normal builds consume the committed reviewed pixels and never run this tool.
"""

from hashlib import sha256
import json
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont


TILE_NAMES = (
    "left_roof", "roof_a", "roof_b", "right_roof",
    "facade_a", "window", "service", "facade_b",
)
ERAS = (
    {
        "name": "1950s",
        "source": "assets/raw/rooftops/masters/rooftops_1950s.png",
        "size": (2048, 2048),
        "palette": (
            (224, 224, 224), (144, 144, 144),
            (80, 80, 80), (24, 24, 24),
        ),
        "roles": {
            "surface": 0, "outline": 3, "lip": 1, "shadow": 2,
            "roof": 2, "wall": 1, "wall_alt": 2, "connector": 1,
            "mortar": 3, "frame": 0, "glass": 3, "glass_hi": 2,
            "accent": 0, "accent2": 2, "metal": 1,
        },
    },
    {
        "name": "1980s",
        "source": "assets/raw/rooftops/masters/rooftops_1980s.png",
        "size": (2912, 1440),
        "palette": (
            (224, 224, 192), (168, 200, 200), (40, 208, 208),
            (32, 144, 160), (240, 104, 96), (176, 72, 120),
            (248, 200, 72), (72, 120, 176), (40, 88, 144),
            (24, 40, 80), (104, 152, 160), (72, 72, 112),
        ),
        "roles": {
            "surface": 2, "outline": 9, "lip": 4, "shadow": 11,
            "roof": 3, "wall": 10, "wall_alt": 5, "connector": 10,
            "mortar": 9, "frame": 6, "glass": 8, "glass_hi": 2,
            "accent": 4, "accent2": 5, "metal": 1,
        },
    },
    {
        "name": "2000s",
        "source": "assets/raw/rooftops/masters/rooftops_2000s.png",
        "size": (2912, 1440),
        "palette": (
            (192, 208, 216), (152, 168, 184), (128, 136, 144),
            (136, 112, 112), (104, 88, 96), (112, 168, 200),
            (64, 120, 168), (40, 72, 112), (32, 48, 88),
            (72, 80, 96), (176, 184, 192), (64, 128, 136),
            (232, 184, 96), (48, 56, 72), (112, 120, 128),
        ),
        "roles": {
            "surface": 0, "outline": 8, "lip": 1, "shadow": 13,
            "roof": 9, "wall": 2, "wall_alt": 3, "connector": 2,
            "mortar": 4, "frame": 10, "glass": 6, "glass_hi": 5,
            "accent": 11, "accent2": 12, "metal": 1,
        },
    },
    {
        "name": "modern",
        "source": "assets/raw/rooftops/masters/rooftops_modern.png",
        "size": (2912, 1440),
        "palette": (
            (216, 216, 208), (176, 176, 168), (136, 136, 136),
            (112, 120, 128), (104, 160, 184), (56, 112, 152),
            (32, 64, 96), (40, 40, 48), (24, 24, 32),
            (64, 64, 72), (192, 200, 200), (88, 120, 72),
            (136, 144, 80), (224, 176, 88), (112, 80, 64),
        ),
        "roles": {
            "surface": 10, "outline": 8, "lip": 3, "shadow": 7,
            "roof": 9, "wall": 1, "wall_alt": 9, "connector": 1,
            "mortar": 7, "frame": 10, "glass": 5, "glass_hi": 4,
            "accent": 11, "accent2": 13, "metal": 3,
        },
    },
)
OUT_DIR = Path("assets/raw/rooftops/reviewed")
MANIFEST = OUT_DIR / "review_manifest.json"
QA_DIR = Path("build-assets/rooftops")
TILE_SIZE = 16


def file_sha(path: Path) -> str:
    return sha256(path.read_bytes()).hexdigest()


def blank(color):
    return np.full((TILE_SIZE, TILE_SIZE), color, dtype=np.uint8)


def rect(tile, x0, y0, x1, y1, color):
    tile[y0:y1, x0:x1] = color


def hline(tile, y, x0, x1, color):
    tile[y, x0:x1] = color


def vline(tile, x, y0, y1, color):
    tile[y0:y1, x] = color


def draw_bricks(tile, mortar, y_rows=(5, 10, 14)):
    for row_index, y in enumerate(y_rows):
        hline(tile, y, 1, 15, mortar)
        starts = (4, 10) if row_index % 2 == 0 else (2, 7, 12)
        previous = 1 if row_index == 0 else y_rows[row_index - 1] + 1
        for x in starts:
            vline(tile, x, previous, y, mortar)


def roof_base(roles):
    tile = blank(roles["wall"])
    tile[0, :] = roles["surface"]
    tile[1, :] = roles["outline"]
    tile[2, :] = roles["lip"]
    tile[3, :] = roles["shadow"]
    tile[4:8, :] = roles["roof"]
    tile[7, :] = roles["outline"]
    return tile


def seal_roof(tile, connector, roles, outer_left=False, outer_right=False):
    if outer_left:
        tile[1:, 0] = roles["outline"]
        tile[2:, 1] = roles["shadow"]
    else:
        tile[:, 0] = connector
    if outer_right:
        tile[1:, 15] = roles["outline"]
        tile[2:, 14] = roles["shadow"]
    else:
        tile[:, 15] = connector
    tile[0, :] = roles["surface"]


def seal_facade(tile, connector):
    tile[0, :] = connector
    tile[15, :] = connector
    tile[:, 0] = connector
    tile[:, 15] = connector


def author_roofs(era):
    name = era["name"]
    r = era["roles"]
    base = roof_base(r)
    connector = base[:, 0].copy()
    left = base.copy()
    roof_a = base.copy()
    roof_b = base.copy()
    right = base.copy()

    if name == "1950s":
        draw_bricks(roof_a, r["mortar"], (10, 14))
        rect(roof_b, 4, 9, 12, 14, r["outline"])
        rect(roof_b, 5, 10, 11, 13, r["metal"])
        hline(roof_b, 11, 5, 11, r["outline"])
        hline(roof_b, 13, 3, 13, r["outline"])
        hline(left, 11, 2, 14, r["mortar"])
        hline(right, 11, 1, 14, r["mortar"])
    elif name == "1980s":
        hline(roof_a, 8, 1, 15, r["accent"])
        hline(roof_a, 9, 1, 15, r["frame"])
        rect(roof_a, 6, 11, 10, 14, r["accent2"])
        rect(roof_a, 7, 10, 9, 12, r["frame"])
        hline(roof_b, 8, 1, 15, r["accent2"])
        rect(roof_b, 4, 10, 12, 14, r["outline"])
        rect(roof_b, 5, 11, 11, 13, r["glass"])
        hline(left, 9, 2, 15, r["accent"])
        hline(right, 9, 1, 14, r["accent"])
    elif name == "2000s":
        roof_a[8:, :] = r["wall_alt"]
        draw_bricks(roof_a, r["mortar"], (11, 14))
        rect(roof_a, 4, 5, 10, 7, r["metal"])
        roof_b[8:, :] = r["wall"]
        rect(roof_b, 3, 9, 13, 14, r["outline"])
        rect(roof_b, 4, 10, 12, 13, r["glass"])
        vline(roof_b, 8, 10, 13, r["frame"])
        hline(left, 10, 2, 15, r["mortar"])
        hline(right, 10, 1, 14, r["mortar"])
    else:
        hline(roof_a, 4, 2, 14, r["accent"])
        hline(roof_a, 5, 3, 13, r["accent"])
        rect(roof_a, 5, 9, 11, 13, r["outline"])
        rect(roof_a, 6, 10, 10, 12, r["metal"])
        rect(roof_b, 3, 9, 13, 14, r["outline"])
        rect(roof_b, 4, 10, 12, 13, r["glass"])
        hline(roof_b, 11, 4, 12, r["glass_hi"])
        vline(roof_b, 8, 10, 13, r["frame"])
        hline(left, 10, 2, 15, r["shadow"])
        hline(right, 10, 1, 14, r["shadow"])

    seal_roof(left, connector, r, outer_left=True)
    seal_roof(roof_a, connector, r)
    seal_roof(roof_b, connector, r)
    seal_roof(right, connector, r, outer_right=True)
    return [left, roof_a, roof_b, right]


def author_facades(era):
    name = era["name"]
    r = era["roles"]
    facade_a = blank(r["wall"])
    window = blank(r["wall"])
    service = blank(r["wall"])
    facade_b = blank(r["wall_alt"])

    if name == "1950s":
        draw_bricks(facade_a, r["mortar"], (5, 10, 14))
        rect(facade_b, 3, 2, 13, 14, r["accent"])
        rect(facade_b, 4, 3, 12, 13, r["wall"])
        vline(facade_b, 8, 3, 13, r["shadow"])
        hline(facade_b, 8, 4, 12, r["shadow"])
    elif name == "1980s":
        rect(facade_a, 2, 2, 7, 8, r["metal"])
        rect(facade_a, 8, 2, 14, 8, r["glass_hi"])
        hline(facade_a, 9, 2, 14, r["accent"])
        hline(facade_a, 11, 2, 14, r["frame"])
        rect(facade_b, 2, 2, 14, 14, r["accent2"])
        hline(facade_b, 8, 2, 14, r["accent"])
        hline(facade_b, 10, 2, 14, r["glass_hi"])
        vline(facade_b, 5, 2, 14, r["outline"])
        vline(facade_b, 10, 2, 14, r["outline"])
    elif name == "2000s":
        facade_a[:, :] = r["wall_alt"]
        draw_bricks(facade_a, r["mortar"], (5, 10, 14))
        rect(facade_b, 2, 2, 14, 14, r["wall"])
        vline(facade_b, 6, 2, 14, r["accent"])
        vline(facade_b, 7, 2, 14, r["metal"])
        hline(facade_b, 8, 2, 14, r["mortar"])
    else:
        rect(facade_a, 2, 2, 14, 14, r["wall"])
        vline(facade_a, 7, 2, 14, r["shadow"])
        hline(facade_a, 8, 2, 14, r["shadow"])
        rect(facade_b, 2, 2, 14, 14, r["wall_alt"])
        hline(facade_b, 5, 2, 14, r["shadow"])
        hline(facade_b, 10, 2, 14, r["shadow"])
        rect(facade_b, 3, 7, 13, 9, r["accent2"])

    rect(window, 2, 2, 14, 14, r["outline"])
    rect(window, 3, 3, 13, 13, r["frame"])
    rect(window, 4, 4, 12, 12, r["glass"])
    rect(window, 4, 4, 6, 7, r["glass_hi"])
    vline(window, 8, 4, 12, r["outline"])
    hline(window, 8, 4, 12, r["outline"])
    hline(window, 13, 2, 14, r["shadow"])

    if name == "1950s":
        vline(service, 3, 2, 14, r["outline"])
        vline(service, 5, 2, 14, r["metal"])
        hline(service, 5, 2, 14, r["outline"])
        hline(service, 10, 2, 14, r["outline"])
        vline(service, 12, 4, 14, r["outline"])
    else:
        rect(service, 2, 3, 9, 10, r["outline"])
        rect(service, 3, 4, 8, 9, r["metal"])
        hline(service, 5, 3, 8, r["outline"])
        hline(service, 7, 3, 8, r["outline"])
        vline(service, 11, 2, 13, r["outline"])
        vline(service, 12, 2, 13, r["metal"])
        hline(service, 12, 7, 9, r["accent"])
        rect(service, 9, 11, 14, 14, r["outline"])
        rect(service, 10, 12, 13, 13, r["accent2"])

    for tile in (facade_a, window, service, facade_b):
        seal_facade(tile, r["connector"])
    return [facade_a, window, service, facade_b]


def author_tiles(era):
    return author_roofs(era) + author_facades(era)


def validate_authored_tiles(tiles, era):
    name = era["name"]
    palette_size = len(era["palette"])
    if len(tiles) != len(TILE_NAMES):
        raise SystemExit(f"{name}: expected {len(TILE_NAMES)} authored tiles")
    for tile_name, tile in zip(TILE_NAMES, tiles):
        if tile.shape != (TILE_SIZE, TILE_SIZE):
            raise SystemExit(f"{name} {tile_name}: invalid authored shape {tile.shape}")
        if int(tile.min()) < 0 or int(tile.max()) >= palette_size:
            raise SystemExit(f"{name} {tile_name}: authored palette index is out of range")

    surface = tiles[0][0, :]
    for tile_index in range(1, 4):
        if not np.array_equal(tiles[tile_index][0, :], surface):
            raise SystemExit(f"{name}: roof collision rows differ")

    roof_joins = (
        (0, 1), (0, 2),
        (1, 1), (1, 2), (1, 3),
        (2, 1), (2, 2), (2, 3),
    )
    for left, right in roof_joins:
        if not np.array_equal(tiles[left][:, -1], tiles[right][:, 0]):
            raise SystemExit(
                f"{name}: {TILE_NAMES[left]} -> {TILE_NAMES[right]} roof seam differs"
            )

    for first in range(4, 8):
        for second in range(4, 8):
            if not np.array_equal(tiles[first][:, -1], tiles[second][:, 0]):
                raise SystemExit(
                    f"{name}: {TILE_NAMES[first]} -> {TILE_NAMES[second]} facade seam differs"
                )
            if not np.array_equal(tiles[first][-1, :], tiles[second][0, :]):
                raise SystemExit(
                    f"{name}: {TILE_NAMES[first]} over {TILE_NAMES[second]} facade seam differs"
                )


def facade_tile_index(world_column, row):
    """Mirror the runtime's structured five-column architectural rhythm."""
    bay = world_column % 5
    if bay in (1, 3):
        return 5
    if bay == 4 and row % 3 == 1:
        return 6
    return 7 if (world_column // 5) & 1 else 4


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
    canvas = Image.new("RGB", (tile_px * 15, row_h * len(ERAS)), (22, 24, 28))
    for era_index, tiles in enumerate(era_tiles):
        top_sequences = ((0, 1, 2, 1, 3), (0, 2, 1, 2, 3))
        base_y = era_index * row_h
        for sequence_index, sequence in enumerate(top_sequences):
            for x_index, tile_index in enumerate(sequence):
                image = tiles[tile_index].resize((tile_px, tile_px), Image.Resampling.NEAREST)
                canvas.paste(image, (x_index * tile_px, base_y + sequence_index * tile_px))
        for row in range(3):
            for column in range(10):
                tile_index = facade_tile_index(column, row)
                image = tiles[tile_index].resize((tile_px, tile_px), Image.Resampling.NEAREST)
                canvas.paste(image, ((5 + column) * tile_px, base_y + row * tile_px))
    canvas.save(QA_DIR / "seams.png")


def render_collision_preview(era_tiles):
    scale = 8
    tile_px = TILE_SIZE * scale
    width = tile_px * 10
    era_h = tile_px * 4 + 24
    canvas = Image.new("RGB", (width, era_h * len(ERAS)), (18, 20, 26))
    draw = ImageDraw.Draw(canvas)
    for era_index, (era, tiles) in enumerate(zip(ERAS, era_tiles)):
        base_y = era_index * era_h + 20
        sequence = (0, 1, 2, 1, 2, 1, 2, 1, 2, 3)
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

        indices = author_tiles(era)
        validate_authored_tiles(indices, era)
        palette = list(era["palette"])
        surface_index = era["roles"]["surface"]
        repair_masks = [np.zeros((TILE_SIZE, TILE_SIZE), dtype=bool)
                        for _ in indices]
        era_dir = OUT_DIR / era["name"]
        era_dir.mkdir(parents=True, exist_ok=True)
        tile_entries = []
        output_images = []
        for tile_name, tile_indices, repair_mask in zip(
                TILE_NAMES, indices, repair_masks):
            rgb = np.asarray(palette, dtype=np.uint8)[tile_indices]
            image = Image.fromarray(rgb, "RGB")
            path = era_dir / f"{tile_name}.png"
            image.save(path)
            output_images.append(image)
            tile_entries.append({
                "name": tile_name,
                "authoring": "master-derived final-resolution pixel recipe",
                "source_roi": None,
                "source_surface_y": None,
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
            "palette_cap": len(palette),
            "palette": [list(color) for color in palette],
            "surface_palette_index": surface_index,
            "surface_policy": "authored shared walkable cap at final 16x16 resolution",
            "authoring_policy": "master-derived final-resolution pixel reconstruction; no resize",
            "tiles": tile_entries,
        })
        preview_tiles.append(output_images)
        preview_masks.append(repair_masks)
        print(
            f"{era['name']}: {len(palette)} colors, final-resolution connectors validated"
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
