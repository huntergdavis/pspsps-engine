#!/usr/bin/env python3
"""Generate the resident PS1 treat and hazard atlas from reviewed cutouts."""

from pathlib import Path

import numpy as np
from PIL import Image, ImageOps


STYLES = (
    ("FIFTIES", "1950s", 4),
    ("EIGHTIES", "1980s", 12),
    ("LCD", "2000s", 15),
    ("MODERN", "modern", 15),
)
KINDS = (
    ("TREAT", 20, 14),
    ("HAZARD", 16, 16),
)
SOURCE_DIR = Path("assets/raw/gameplay-items/cleaned")
OUT = Path("src/ps1/generated/p3_ps1_gameplay_items.h")
PREVIEW = Path("build-assets/gameplay_items_preview.png")
CELL_WIDTH = 20
CELL_HEIGHT = 16
ATLAS_WIDTH = CELL_WIDTH * len(STYLES)
ATLAS_HEIGHT = CELL_HEIGHT * len(KINDS)


def rgb15(rgb: np.ndarray) -> int:
    r, g, b = (int(value) for value in rgb)
    value = (r >> 3) | ((g >> 3) << 5) | ((b >> 3) << 10)
    return value if value != 0 else 0x0421


def fit_cutout(image: Image.Image, max_width: int, max_height: int) -> Image.Image:
    alpha = np.asarray(image.getchannel("A"), dtype=np.uint8)
    ys, xs = np.nonzero(alpha >= 128)
    if len(xs) == 0:
        raise SystemExit("reviewed cutout has no opaque foreground")
    image = image.crop((xs.min(), ys.min(), xs.max() + 1, ys.max() + 1))

    scale = min(max_width / image.width, max_height / image.height)
    width = max(1, min(max_width, round(image.width * scale)))
    height = max(1, min(max_height, round(image.height * scale)))
    resized = image.convert("RGBa").resize(
        (width, height), Image.Resampling.LANCZOS
    ).convert("RGBA")
    rgba = np.asarray(resized, dtype=np.uint8).copy()
    rgba[..., 3] = np.where(rgba[..., 3] >= 128, 255, 0).astype(np.uint8)
    rgba[rgba[..., 3] == 0, :3] = 0
    return Image.fromarray(rgba, "RGBA")


def quantize_cell(image: Image.Image, color_count: int, grayscale: bool):
    rgba = np.asarray(image, dtype=np.uint8)
    opaque = rgba[..., 3] == 255
    if not opaque.any() or opaque.all():
        raise SystemExit("item cell must contain foreground and transparency")

    rgb = rgba[..., :3]
    if grayscale:
        rgb = np.asarray(
            ImageOps.grayscale(Image.fromarray(rgb, "RGB")).convert("RGB"),
            dtype=np.uint8,
        )

    foreground = Image.fromarray(rgb[opaque].reshape(1, -1, 3), "RGB")
    quantized = foreground.quantize(
        colors=color_count,
        method=Image.Quantize.MEDIANCUT,
        dither=Image.Dither.NONE,
    )
    palette = np.asarray(
        quantized.getpalette()[:color_count * 3], dtype=np.uint8
    ).reshape(-1, 3)
    indices = np.zeros((CELL_HEIGHT, CELL_WIDTH), dtype=np.uint8)
    indices[opaque] = np.asarray(quantized, dtype=np.uint8).reshape(-1) + 1

    clut = [0] + [rgb15(color) for color in palette]
    clut.extend([0] * (16 - len(clut)))
    preview = np.zeros((CELL_HEIGHT, CELL_WIDTH, 4), dtype=np.uint8)
    preview[opaque, :3] = palette[indices[opaque] - 1]
    preview[opaque, 3] = 255
    return indices, clut, Image.fromarray(preview, "RGBA")


def build_cell(kind_name: str, suffix: str, max_width: int, max_height: int,
               color_count: int, grayscale: bool):
    path = SOURCE_DIR / f"{kind_name.lower()}_{suffix}.png"
    image = Image.open(path).convert("RGBA")
    alpha = np.asarray(image.getchannel("A"), dtype=np.uint8)
    if not np.any(alpha == 0) or not np.any(alpha == 255):
        raise SystemExit(f"{path}: expected foreground and transparent pixels")
    if np.any((alpha != 0) & (alpha != 255)):
        raise SystemExit(f"{path}: expected reviewed binary alpha")

    cutout = fit_cutout(image, max_width, max_height)
    cell = Image.new("RGBA", (CELL_WIDTH, CELL_HEIGHT), (0, 0, 0, 0))
    x = (CELL_WIDTH - cutout.width) // 2
    y = CELL_HEIGHT - cutout.height
    cell.alpha_composite(cutout, (x, y))
    return quantize_cell(cell, color_count, grayscale)


def write_header(atlas: np.ndarray, cluts: list[list[list[int]]]) -> None:
    packed = atlas.reshape(ATLAS_HEIGHT, ATLAS_WIDTH // 4, 4).astype(np.uint16)
    words = (
        packed[..., 0]
        | (packed[..., 1] << 4)
        | (packed[..., 2] << 8)
        | (packed[..., 3] << 12)
    ).reshape(-1)

    lines = [
        "#ifndef P3_PS1_GAMEPLAY_ITEMS_H",
        "#define P3_PS1_GAMEPLAY_ITEMS_H",
        "",
        "/* Generated from assets/raw/gameplay-items/cleaned by",
        " * tools/gen_gameplay_items.py. Resident transparent 4bpp atlas;",
        " * palette index 0 is transparent. Do not hand-edit. */",
        "",
        "#include <stdint.h>",
        "",
        f"#define P3_PS1_ITEM_STYLE_COUNT {len(STYLES)}u",
        f"#define P3_PS1_ITEM_KIND_COUNT {len(KINDS)}u",
        f"#define P3_PS1_ITEM_CELL_W {CELL_WIDTH}u",
        f"#define P3_PS1_ITEM_CELL_H {CELL_HEIGHT}u",
        f"#define P3_PS1_ITEM_ATLAS_W {ATLAS_WIDTH}u",
        f"#define P3_PS1_ITEM_ATLAS_H {ATLAS_HEIGHT}u",
        f"#define P3_PS1_ITEM_ATLAS_WORD_COUNT {len(words)}u",
        "",
        "#define P3_PS1_ITEM_TREAT 0u",
        "#define P3_PS1_ITEM_HAZARD 1u",
        "",
        "static const uint16_t P3_PS1_ITEM_ATLAS_WORDS[",
        "    P3_PS1_ITEM_ATLAS_WORD_COUNT] __attribute__((aligned(4))) = {",
        "    " + ",".join(str(int(word)) for word in words),
        "};",
        "",
        "static const uint16_t P3_PS1_ITEM_CLUTS[P3_PS1_ITEM_KIND_COUNT]",
        "    [P3_PS1_ITEM_STYLE_COUNT][16] __attribute__((aligned(4))) = {",
    ]
    for kind_cluts in cluts:
        lines.append("    {")
        for clut in kind_cluts:
            lines.append("        { " + ",".join(str(value) for value in clut) + " },")
        lines.append("    },")
    lines.extend(("};", "", "#endif", ""))
    OUT.parent.mkdir(parents=True, exist_ok=True)
    OUT.write_text("\n".join(lines), encoding="ascii")


def write_preview(previews: list[list[Image.Image]]) -> None:
    scale = 8
    backdrop = Image.new("RGB", (ATLAS_WIDTH * scale, ATLAS_HEIGHT * scale),
                         (24, 116, 112))
    for kind_index, row in enumerate(previews):
        for style_index, item in enumerate(row):
            item = item.resize(
                (CELL_WIDTH * scale, CELL_HEIGHT * scale),
                Image.Resampling.NEAREST,
            )
            backdrop.paste(
                item,
                (style_index * CELL_WIDTH * scale,
                 kind_index * CELL_HEIGHT * scale),
                item,
            )
    PREVIEW.parent.mkdir(parents=True, exist_ok=True)
    backdrop.save(PREVIEW)


def main() -> None:
    if ATLAS_WIDTH % 4 != 0:
        raise SystemExit("4bpp atlas width must be divisible by four texels")
    if ATLAS_WIDTH > 256 or ATLAS_HEIGHT > 256:
        raise SystemExit("item atlas exceeds one PS1 texture page")

    atlas = np.zeros((ATLAS_HEIGHT, ATLAS_WIDTH), dtype=np.uint8)
    all_cluts: list[list[list[int]]] = []
    all_previews: list[list[Image.Image]] = []

    for kind_index, (kind_name, max_width, max_height) in enumerate(KINDS):
        kind_cluts = []
        kind_previews = []
        for style_index, (style_name, suffix, color_count) in enumerate(STYLES):
            indices, clut, preview = build_cell(
                kind_name, suffix, max_width, max_height, color_count,
                style_index == 0,
            )
            x = style_index * CELL_WIDTH
            y = kind_index * CELL_HEIGHT
            atlas[y:y + CELL_HEIGHT, x:x + CELL_WIDTH] = indices
            kind_cluts.append(clut)
            kind_previews.append(preview)
            print(
                f"{kind_name}/{style_name}: {color_count} colors, "
                f"{np.count_nonzero(indices)} opaque texels"
            )
        all_cluts.append(kind_cluts)
        all_previews.append(kind_previews)

    if atlas.max() > 15:
        raise SystemExit("atlas contains an invalid 4bpp palette index")
    write_header(atlas, all_cluts)
    write_preview(all_previews)
    print(f"wrote {OUT} ({atlas.size // 2 + len(STYLES) * len(KINDS) * 32} bytes)")
    print(f"wrote {PREVIEW}")


if __name__ == "__main__":
    main()
