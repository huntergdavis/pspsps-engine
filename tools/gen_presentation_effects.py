#!/usr/bin/env python3
"""Generate resident PS1 takeover cards from reviewed transparent masters.

Levels 1 and 2 are authored at 160x120 and nearest-scaled to the physical
320x240 display; levels 3 and 4 use 256x192. Every output is 4bpp with palette
index 0 transparent and the remaining palette reserved for foreground art.
"""

from collections import deque
from pathlib import Path

import numpy as np
from PIL import Image, ImageOps


STYLES = (
    ("FIFTIES", 160, 120, 4),
    ("CRT", 160, 120, 12),
    ("LCD", 256, 192, 15),
    ("REAL", 256, 192, 15),
)
EFFECTS = (
    ("OOPS", (
        "assets/raw/effects/cleaned/oops_1950s.png",
        "assets/raw/effects/cleaned/oops_1980s.png",
        "assets/raw/effects/cleaned/oops_2000s.png",
        "assets/raw/effects/cleaned/oops_modern.png",
    )),
    ("GOOD_BOY", (
        "assets/raw/effects/cleaned/good_boy_1950s.png",
        "assets/raw/effects/cleaned/good_boy_1980s.png",
        "assets/raw/effects/cleaned/good_boy_2000s.png",
        "assets/raw/effects/cleaned/good_boy_modern.png",
    )),
)
BACKDROPS = (
    ((220, 218, 208), (32, 36, 68), (14, 28, 64), (220, 20, 72)),
    ((18, 18, 18), (42, 38, 76), (14, 36, 82), (30, 30, 34)),
)
OUT = Path("src/ps1/generated/p3_ps1_effect_assets.h")
PREVIEW = Path("build-assets/presentation_effects_preview.png")
MIN_COMPONENT_PIXELS = {
    # Remove only isolated matte crumbs; intentional brackets, shards, and
    # pixel blocks are larger connected components.
    ("OOPS", "LCD"): 20,
}
FIFTIES_GOOD_BOY_PALETTE = np.asarray(
    ((24, 24, 24), (104, 104, 104), (200, 200, 200), (248, 248, 248)),
    dtype=np.uint8,
)


def rgb15(rgb):
    r, g, b = (int(value) for value in rgb)
    value = (r >> 3) | ((g >> 3) << 5) | ((b >> 3) << 10)
    # A zero CLUT word is transparent on PS1 even when the texel index is not.
    return value if value != 0 else 0x0421


def rgb15_preview(value):
    """Expand a PS1 BGR555 word exactly as the renderer displays it."""
    return (
        (value & 0x1F) << 3,
        ((value >> 5) & 0x1F) << 3,
        ((value >> 10) & 0x1F) << 3,
    )


def crop_4_3(image):
    width, height = image.size
    target_width = (height * 4) // 3
    if target_width <= width:
        left = (width - target_width) // 2
        return image.crop((left, 0, left + target_width, height))
    target_height = (width * 3) // 4
    top = (height - target_height) // 2
    return image.crop((0, top, width, top + target_height))


def trim_small_components(mask, minimum_pixels):
    """Remove isolated 8-connected alpha fragments below a reviewed size."""
    height, width = mask.shape
    seen = np.zeros_like(mask)
    trimmed = mask.copy()
    removed = 0

    for y in range(height):
        for x in range(width):
            if not mask[y, x] or seen[y, x]:
                continue
            pending = deque(((y, x),))
            seen[y, x] = True
            component = []
            while pending:
                yy, xx = pending.popleft()
                component.append((yy, xx))
                for dy, dx in (
                    (-1, -1), (-1, 0), (-1, 1),
                    (0, -1),             (0, 1),
                    (1, -1),  (1, 0),    (1, 1),
                ):
                    ny = yy + dy
                    nx = xx + dx
                    if (0 <= ny < height and 0 <= nx < width and
                            mask[ny, nx] and not seen[ny, nx]):
                        seen[ny, nx] = True
                        pending.append((ny, nx))
            if len(component) < minimum_pixels:
                for yy, xx in component:
                    trimmed[yy, xx] = False
                removed += len(component)
    return trimmed, removed


def exterior_ring(mask):
    """Return the one-pixel 8-connected ring immediately outside a mask."""
    height, width = mask.shape
    padded = np.pad(mask, 1)
    expanded = np.zeros_like(mask)
    for dy in range(3):
        for dx in range(3):
            expanded |= padded[dy:dy + height, dx:dx + width]
    return expanded & ~mask


def trim_keyed_residue(rgba, mask, effect_name, style_name):
    """Remove reviewed neutral checker residue without touching colored bars."""
    if (effect_name, style_name) != ("OOPS", "LCD"):
        return mask, 0

    rgb = rgba[..., :3].astype(np.int16)
    chroma = rgb.max(axis=2) - rgb.min(axis=2)
    lightness = rgb.mean(axis=2)
    neutral = (chroma <= 64) & (lightness >= 100)
    reviewed = np.zeros_like(mask)
    reviewed[49:60, 89:125] = True   # between the upper speed lines
    reviewed[128:139, 190:217] = True  # around the lower-right speed lines
    remove = mask & neutral & reviewed
    trimmed = mask.copy()
    trimmed[remove] = False
    return trimmed, int(remove.sum())


def build_asset(path, effect_name, style_name, width, height, color_count):
    source = Image.open(path).convert("RGBA")
    alpha = np.asarray(source.getchannel("A"), dtype=np.uint8)
    if alpha.min() != 0 or alpha.max() != 255:
        raise SystemExit(f"{path}: expected foreground and transparent pixels")
    if np.any((alpha != 0) & (alpha != 255)):
        raise SystemExit(f"{path}: expected reviewed binary alpha")

    image = crop_4_3(source)
    image = image.convert("RGBa").resize(
        (width, height), Image.Resampling.LANCZOS
    ).convert("RGBA")
    rgba = np.asarray(image, dtype=np.uint8).copy()
    opaque = rgba[..., 3] >= 128
    opaque, keyed_pixels = trim_keyed_residue(
        rgba, opaque, effect_name, style_name
    )
    minimum_pixels = MIN_COMPONENT_PIXELS.get((effect_name, style_name), 0)
    trimmed_pixels = keyed_pixels
    if minimum_pixels > 0:
        opaque, small_pixels = trim_small_components(opaque, minimum_pixels)
        trimmed_pixels += small_pixels
    if not opaque.any() or opaque.all():
        raise SystemExit(f"{path}: invalid foreground coverage after resize")

    rgb = rgba[..., :3]
    fixed_palette = None
    keyline_pixels = 0
    if style_name == "FIFTIES":
        rgb = np.asarray(
            ImageOps.grayscale(Image.fromarray(rgb, "RGB")).convert("RGB"),
            dtype=np.uint8,
        )
        if effect_name == "GOOD_BOY":
            # The source uses black letter faces, which disappear over level
            # 1's black television field. A period-appropriate negative-print
            # treatment makes the faces white while retaining dark depth and
            # outlines around the lettering.
            rgb = 255 - rgb
            keyline = exterior_ring(opaque)
            opaque |= keyline
            rgb[keyline] = FIFTIES_GOOD_BOY_PALETTE[0]
            fixed_palette = FIFTIES_GOOD_BOY_PALETTE
            keyline_pixels = int(keyline.sum())

    if fixed_palette is not None:
        palette_rgb = fixed_palette
        foreground_gray = rgb[opaque, 0].astype(np.int16)
        palette_gray = palette_rgb[:, 0].astype(np.int16)
        foreground_indices = np.abs(
            foreground_gray[:, None] - palette_gray[None, :]
        ).argmin(axis=1).astype(np.uint8)
        if len(np.unique(foreground_indices)) != len(palette_rgb):
            raise SystemExit(f"{path}: not all fixed palette colors are used")
    else:
        foreground = Image.fromarray(rgb[opaque].reshape(1, -1, 3), "RGB")
        quantized = foreground.quantize(
            colors=color_count,
            method=Image.Quantize.MEDIANCUT,
            dither=Image.Dither.NONE,
        )
        palette_rgb = np.asarray(
            quantized.getpalette()[:color_count * 3], dtype=np.uint8
        ).reshape(-1, 3)
        foreground_indices = np.asarray(quantized, dtype=np.uint8).reshape(-1)

    indices = np.zeros((height, width), dtype=np.uint8)
    indices[opaque] = foreground_indices + 1
    if indices.max() > 15 or not np.any(indices == 0):
        raise SystemExit(f"{path}: invalid 4bpp palette indices")

    packed = indices.reshape(height, width // 4, 4).astype(np.uint16)
    words = (packed[..., 0] | (packed[..., 1] << 4) |
             (packed[..., 2] << 8) | (packed[..., 3] << 12)).reshape(-1)
    clut_colors = [rgb15(color) for color in palette_rgb]
    if fixed_palette is not None and len(set(clut_colors)) != len(clut_colors):
        raise SystemExit(f"{path}: fixed colors collapse in PS1 BGR555")
    hardware_palette = np.asarray(
        [rgb15_preview(color) for color in clut_colors], dtype=np.uint8
    )
    clut = [0] + clut_colors
    clut.extend([0] * (16 - len(clut)))

    preview = np.zeros((height, width, 4), dtype=np.uint8)
    preview[opaque, :3] = hardware_palette[indices[opaque] - 1]
    preview[opaque, 3] = 255
    return {
        "width": width,
        "height": height,
        "words": words,
        "clut": clut,
        "preview": Image.fromarray(preview, "RGBA"),
        "coverage": float(opaque.mean()),
        "trimmed_pixels": trimmed_pixels,
        "keyline_pixels": keyline_pixels,
    }


def write_preview(assets):
    canvas = Image.new("RGB", (320 * len(STYLES), 240 * len(EFFECTS)), (0, 0, 0))
    for effect_index, row in enumerate(assets):
        for style_index, asset in enumerate(row):
            image = asset["preview"].resize((320, 240), Image.Resampling.NEAREST)
            stage = Image.new("RGB", (320, 240), BACKDROPS[effect_index][style_index])
            stage.paste(image, (0, 0), image)
            canvas.paste(stage, (style_index * 320, effect_index * 240))
    PREVIEW.parent.mkdir(parents=True, exist_ok=True)
    canvas.save(PREVIEW)


def main():
    assets = []
    for effect_name, paths in EFFECTS:
        row = []
        for (style_name, width, height, colors), path in zip(STYLES, paths):
            asset = build_asset(path, effect_name, style_name, width, height, colors)
            row.append(asset)
            print(
                f"{effect_name}/{style_name}: {width}x{height}, "
                f"{colors} colors, {asset['coverage']:.1%} foreground, "
                f"{len(asset['words']) * 2} bytes, "
                f"{asset['trimmed_pixels']} matte pixels trimmed, "
                f"{asset['keyline_pixels']} keyline pixels"
            )
        assets.append(row)

    lines = [
        "#ifndef P3_PS1_EFFECT_ASSETS_H",
        "#define P3_PS1_EFFECT_ASSETS_H",
        "",
        "/* Generated from assets/raw/effects/cleaned by",
        " * tools/gen_presentation_effects.py. Resident transparent 4bpp",
        " * takeover cards; palette index 0 is transparent. Do not hand-edit. */",
        "",
        "#include <stdint.h>",
        "",
        "typedef struct P3Ps1EffectAsset {",
        "    uint16_t width;",
        "    uint16_t height;",
        "    uint16_t word_count;",
        "    const uint16_t *words;",
        "    const uint16_t *clut;",
        "} P3Ps1EffectAsset;",
        "",
        f"#define P3_PS1_EFFECT_ASSET_KIND_COUNT {len(EFFECTS)}u",
        f"#define P3_PS1_EFFECT_ASSET_STYLE_COUNT {len(STYLES)}u",
        "",
    ]

    for effect_index, (effect_name, _) in enumerate(EFFECTS):
        lines.append(f"#define P3_PS1_EFFECT_ASSET_{effect_name} {effect_index}u")
    lines.append("")

    for effect_index, (effect_name, _) in enumerate(EFFECTS):
        tag_effect = effect_name.lower()
        for style_index, (style_name, _, _, _) in enumerate(STYLES):
            tag = f"{tag_effect}_{style_name.lower()}"
            asset = assets[effect_index][style_index]
            words = ",".join(str(int(word)) for word in asset["words"])
            clut = ",".join(str(int(color)) for color in asset["clut"])
            lines.append(
                f"static const uint16_t p3_fx_{tag}_words[{len(asset['words'])}] = "
                f"{{ {words} }};"
            )
            lines.append(
                f"static const uint16_t p3_fx_{tag}_clut[16] = {{ {clut} }};"
            )
        lines.append("")

    lines.append(
        "static const P3Ps1EffectAsset "
        f"P3_PS1_EFFECT_ASSETS[{len(EFFECTS)}][{len(STYLES)}] = {{"
    )
    for effect_index, (effect_name, _) in enumerate(EFFECTS):
        entries = []
        for style_index, (style_name, _, _, _) in enumerate(STYLES):
            tag = f"{effect_name.lower()}_{style_name.lower()}"
            asset = assets[effect_index][style_index]
            entries.append(
                f"{{ {asset['width']}u, {asset['height']}u, "
                f"{len(asset['words'])}u, p3_fx_{tag}_words, p3_fx_{tag}_clut }}"
            )
        lines.append("    { " + ", ".join(entries) + " },")
    lines.extend(("};", "", "#endif", ""))

    OUT.parent.mkdir(parents=True, exist_ok=True)
    OUT.write_text("\n".join(lines), encoding="ascii")
    write_preview(assets)
    print("wrote", OUT)
    print("wrote", PREVIEW)


if __name__ == "__main__":
    main()
