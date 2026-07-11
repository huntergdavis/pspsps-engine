#!/usr/bin/env python3
"""Generate the four Munchii fidelity styles from their source sheets.

Each style supplies 12 walk frames (two rows of six) and six jump frames (one
row of six). The generated header contains per-tier run-length art and palettes:

  tier 1 (FIFTIES) : monochrome 1950s television cartoon
  tier 2 (CRT)     : faded 1980s broadcast cartoon
  tier 3 (LCD)     : crisp early-2000s game cartoon
  tier 4 (REAL)    : naturalistic real-world beagle

Reads the sheets below (magenta/transparent background) and emits
src/core/p3_munchii_sprite.h. Each animation row is segmented before individual
frames are cropped, so poses may safely cross the nominal six-column layout.
Regenerate after replacing a sheet:

    python3 tools/gen_munchii_sprite.py
"""
import sys
from pathlib import Path
import numpy as np
from PIL import Image

SHEETS = (
    ("FIFTIES", "assets/raw/sprites/munchii_1950s.png"),
    ("CRT", "assets/raw/sprites/munchii_1980s.png"),
    ("LCD", "assets/raw/sprites/munchii_2000s.png"),
    ("REAL", "assets/raw/sprites/munchii_real.png"),
)
OUT = "src/core/p3_munchii_sprite.h"
TARGET_WALK_H = 26   # on-screen height (px) of the standing/walking beagle (tier 4)
MAX_COLORS = 15      # palette entries 1..15; index 0 is transparent
GRID_COLS = 6
WALK_GRID_ROWS = 2
PREVIEW_OUT = "build-assets/munchii_sprite_preview.png"

# The source sheets repeat the running pose every third frame. Their last pose
# in the first walk row is cut by the source canvas itself; REAL also cuts the
# corresponding pose in row two. Substitute the complete matching pose instead
# of inventing missing pixels.
WALK_REPLACEMENTS = {
    "FIFTIES": {5: 2},
    "CRT": {5: 2},
    "LCD": {5: 2},
    "REAL": {5: 2, 11: 8},
}


def component_runs(mask):
    """Return 8-connected foreground components as run lists and bounds.

    A scanline implementation keeps the generator dependency-free while
    avoiding a Python loop over every pixel in these large input sheets.
    """
    parent = []

    def new_label():
        parent.append(len(parent))
        return len(parent) - 1

    def root(label):
        while parent[label] != label:
            parent[label] = parent[parent[label]]
            label = parent[label]
        return label

    def merge(left, right):
        left, right = root(left), root(right)
        if left != right:
            parent[right] = left

    previous = []
    runs = []
    for y, row in enumerate(mask):
        edges = np.diff(np.r_[False, row, False].astype(np.int8))
        starts = np.flatnonzero(edges == 1)
        ends = np.flatnonzero(edges == -1)
        current = []
        previous_index = 0
        for x0, x1 in zip(starts, ends):
            # Runs use an exclusive x1. Keep a previous run when its last pixel
            # is horizontally adjacent to this one, which is exact 8-connectivity.
            while previous_index < len(previous) and previous[previous_index][1] < x0:
                previous_index += 1
            overlaps = []
            index = previous_index
            while index < len(previous) and previous[index][0] <= x1:
                overlaps.append(previous[index][2])
                index += 1
            label = new_label() if not overlaps else overlaps[0]
            for other in overlaps[1:]:
                merge(label, other)
            run = (int(y), int(x0), int(x1), label)
            current.append((int(x0), int(x1), label))
            runs.append(run)
        previous = current

    components = {}
    for y, x0, x1, label in runs:
        label = root(label)
        component = components.setdefault(label, {
            "area": 0, "x0": x0, "y0": y, "x1": x1, "y1": y + 1,
            "runs": [],
        })
        component["area"] += x1 - x0
        component["x0"] = min(component["x0"], x0)
        component["y0"] = min(component["y0"], y)
        component["x1"] = max(component["x1"], x1)
        component["y1"] = max(component["y1"], y + 1)
        component["runs"].append((y, x0, x1))
    return sorted(components.values(), key=lambda component: component["area"], reverse=True)


def background_mask(a):
    """Key only magenta connected to the sheet background.

    The dark plum line around the REAL art is intentional.  Restricting the
    candidate family to bright magenta keeps that line and the pink-brown nose
    detail while still following anti-aliased key-colour pixels.
    """
    r = a[..., 0].astype(int)
    g = a[..., 1].astype(int)
    b = a[..., 2].astype(int)
    alpha_bg = a[..., 3] < 128
    core = ((r > 205) & (b > 195) & (g < 105) &
            ((r - g) > 100) & ((b - g) > 90))
    candidate = ((r > 145) & (b > 140) & (g < 135) &
                 ((r - g) > 55) & ((b - g) > 50))
    result = alpha_bg.copy()
    height, width = candidate.shape

    for component in component_runs(candidate):
        touches_border = (component["x0"] == 0 or component["y0"] == 0 or
                          component["x1"] == width or component["y1"] == height)
        contains_core = any(core[y, x0:x1].any() for y, x0, x1 in component["runs"])
        if not touches_border and not contains_core:
            continue
        for y, x0, x1 in component["runs"]:
            result[y, x0:x1] = True
    return result


def extract_row(im, path, y0, y1, animation, frame_base):
    """Extract six complete poses from one row before cropping any frame."""
    row = np.asarray(im.crop((0, y0, im.width, y1))).copy()
    row[background_mask(row)] = (0, 0, 0, 0)
    components = component_runs(row[..., 3] >= 128)
    if len(components) < GRID_COLS:
        sys.exit(f"{path}: {animation} row at y={y0} has only {len(components)} components")

    anchors = components[:GRID_COLS]
    if anchors[-1]["area"] < anchors[0]["area"] // 4:
        sys.exit(f"{path}: could not distinguish six complete poses in {animation} row at y={y0}")
    anchors = sorted(anchors, key=lambda component: (component["x0"] + component["x1"]) / 2)

    frames = []
    metadata = []
    for offset, component in enumerate(anchors):
        x0 = component["x0"]
        y_min = component["y0"]
        x1 = component["x1"]
        y_max = component["y1"]
        width = x1 - x0
        height = y_max - y_min
        frame = np.zeros((height, width, 4), dtype=np.uint8)
        for y, run_x0, run_x1 in component["runs"]:
            frame[y - y_min, run_x0 - x0:run_x1 - x0] = row[y, run_x0:run_x1]
        frames.append(Image.fromarray(frame, "RGBA"))
        metadata.append({
            "animation": animation,
            "index": frame_base + offset,
            "left": x0 == 0,
            "right": x1 == im.width,
            "top": y0 + y_min == 0,
            "bottom": y0 + y_max == im.height,
        })
    return frames, metadata


def rgb15(r, g, b):
    return (int(r) >> 3) | ((int(g) >> 3) << 5) | ((int(b) >> 3) << 10)


def build_style(name, path):
    im = Image.open(path).convert("RGBA")
    row_edges = [0, round(im.height / 4), round(im.height / 2), im.height]
    walk_top, top_meta = extract_row(im, path, row_edges[0], row_edges[1], "walk", 0)
    walk_bottom, bottom_meta = extract_row(im, path, row_edges[1], row_edges[2], "walk", 6)
    jump_raw, jump_meta = extract_row(im, path, row_edges[2], row_edges[3], "jump", 0)
    walk_raw = walk_top + walk_bottom
    metadata = top_meta + bottom_meta + jump_meta

    replacements = WALK_REPLACEMENTS[name]
    for meta in metadata:
        if meta["animation"] == "walk" and (meta["left"] or meta["right"]):
            if meta["index"] not in replacements:
                sys.exit(f"{path}: walk frame {meta['index']} touches the source canvas horizontally")
        if meta["top"] or meta["bottom"]:
            print(f"warning: {path} {meta['animation']} frame {meta['index']} touches source canvas vertically")
    for target, source in replacements.items():
        walk_raw[target] = walk_raw[source].copy()

    scale = TARGET_WALK_H / max(frame.height for frame in walk_raw)

    def fine(crop):
        return np.asarray(crop.resize((max(1, round(crop.width * scale)),
                                       max(1, round(crop.height * scale))), Image.LANCZOS))

    walk = [fine(frame) for frame in walk_raw]
    jump = [fine(frame) for frame in jump_raw]
    all_frames = walk + jump
    pixels = np.concatenate([frame[frame[..., 3] >= 128][:, :3] for frame in all_frames], axis=0)
    pal_img = Image.fromarray(pixels.reshape(1, -1, 3).astype(np.uint8), "RGB").quantize(
        colors=MAX_COLORS, method=Image.MEDIANCUT)
    palette = np.asarray(pal_img.getpalette()[:MAX_COLORS * 3]).reshape(-1, 3).astype(int)

    def nearest(rgb):
        return int(((palette - rgb.astype(int)) ** 2).sum(axis=1).argmin()) + 1

    def rle(frame):
        h, w = frame.shape[:2]
        runs = []
        for y in range(h):
            x = 0
            while x < w:
                if frame[y, x, 3] < 128:
                    x += 1
                    continue
                color = nearest(frame[y, x, :3])
                x0 = x
                x += 1
                while x < w and frame[y, x, 3] >= 128 and nearest(frame[y, x, :3]) == color:
                    x += 1
                runs.append((y, x0, x - x0, color))
        return w, h, runs

    def outline_rle(frame):
        solid = frame[..., 3] >= 128
        padded = np.pad(solid, 1)
        dilated = np.zeros_like(padded)
        for dy in (-1, 0, 1):
            for dx in (-1, 0, 1):
                dilated[1 + dy:1 + dy + solid.shape[0],
                        1 + dx:1 + dx + solid.shape[1]] |= solid
        outline = dilated & ~padded
        runs = []
        for y, row in enumerate(outline):
            edges = np.diff(np.r_[False, row, False].astype(np.int8))
            starts = np.flatnonzero(edges == 1)
            ends = np.flatnonzero(edges == -1)
            runs.extend((int(y), int(x0), int(x1 - x0), 0)
                        for x0, x1 in zip(starts, ends))
        return runs

    def pack(frame):
        width, height, runs = rle(frame)
        return width, height, runs, outline_rle(frame)

    return {
        "name": name,
        "tag": name.lower(),
        "palette": palette,
        "walk": [pack(frame) for frame in walk],
        "jump": [pack(frame) for frame in jump],
        "walk_images": walk,
        "jump_images": jump,
    }


def write_preview(styles):
    """Write a nearest-neighbour contact sheet of every emitted frame."""
    scale = 4
    cell_w = 40
    cell_h = 48
    rows_per_style = 3
    canvas = Image.new("RGBA",
                       (GRID_COLS * cell_w * scale,
                        len(styles) * rows_per_style * cell_h * scale),
                       (28, 30, 42, 255))
    for style_index, style in enumerate(styles):
        rows = [style["walk_images"][:6], style["walk_images"][6:], style["jump_images"]]
        for row_index, frames in enumerate(rows):
            for column, frame in enumerate(frames):
                image = Image.fromarray(frame, "RGBA").resize(
                    (frame.shape[1] * scale, frame.shape[0] * scale), Image.NEAREST)
                cell_x = column * cell_w * scale
                cell_y = (style_index * rows_per_style + row_index) * cell_h * scale
                x = cell_x + (cell_w * scale - image.width) // 2
                y = cell_y + cell_h * scale - image.height - 8
                canvas.alpha_composite(image, (x, y))

    output = Path(PREVIEW_OUT)
    output.parent.mkdir(parents=True, exist_ok=True)
    canvas.convert("RGB").save(output)


def main():
    styles = [build_style(name, path) for name, path in SHEETS]
    L = [
        "#ifndef P3_MUNCHII_SPRITE_H",
        "#define P3_MUNCHII_SPRITE_H",
        "",
        "/* Per-fidelity Munchii art generated from assets/raw/sprites by",
        " * tools/gen_munchii_sprite.py. Each style has its own 15-colour palette",
        " * and 12 walk + 6 jump run-length frames. Do not hand-edit. */",
        "",
        "#include <stdint.h>",
        "",
        "typedef struct { uint8_t y, x, len, color; } P3MunchiiRun;",
        "typedef struct { uint8_t w, h; uint16_t run_count; const P3MunchiiRun *runs;",
        "                 uint16_t outline_run_count; const P3MunchiiRun *outline_runs; } P3MunchiiSprFrame;",
        "typedef struct { const uint16_t *palette; const P3MunchiiSprFrame *walk;",
        "                 const P3MunchiiSprFrame *jump; uint16_t walk_count; uint16_t jump_count; } P3MunchiiStyle;",
        "",
        f"#define P3_MUNCHII_SPR_COLORS {MAX_COLORS + 1}u",
    ]
    for index, style in enumerate(styles):
        L.append(f"#define P3_MUNCHII_STYLE_{style['name']} {index}u")
    L.append(f"#define P3_MUNCHII_STYLE_COUNT {len(styles)}u")
    L.append("")

    for style in styles:
        tag = style["tag"]
        palette = style["palette"]
        values = ["0"] + [str(rgb15(*palette[i])) for i in range(MAX_COLORS)]
        L.append(f"static const uint16_t p3_ms_{tag}_palette[{MAX_COLORS + 1}] = {{ {', '.join(values)} }};")
        for anim in ("walk", "jump"):
            for index, (_, _, runs, outline_runs) in enumerate(style[anim]):
                values = ", ".join(f"{{{y},{x},{length},{color}}}" for y, x, length, color in runs)
                L.append(f"static const P3MunchiiRun p3_ms_{tag}_{anim}{index}_r[] = {{ {values} }};")
                outline_values = ", ".join(
                    f"{{{y},{x},{length},{color}}}" for y, x, length, color in outline_runs)
                L.append(f"static const P3MunchiiRun p3_ms_{tag}_{anim}{index}_o[] = {{ {outline_values} }};")
        for anim in ("walk", "jump"):
            frames = style[anim]
            entries = [f"{{ {w},{h},{len(runs)}u,p3_ms_{tag}_{anim}{index}_r,"
                       f"{len(outline_runs)}u,p3_ms_{tag}_{anim}{index}_o }}"
                       for index, (w, h, runs, outline_runs) in enumerate(frames)]
            L.append(f"static const P3MunchiiSprFrame p3_ms_{tag}_{anim}[{len(frames)}] = {{ {', '.join(entries)} }};")
        L.append("")

    L.append(f"static const P3MunchiiStyle P3_MUNCHII_STYLES[{len(styles)}] = {{")
    for style in styles:
        tag = style["tag"]
        L.append(f"    {{ p3_ms_{tag}_palette, p3_ms_{tag}_walk, p3_ms_{tag}_jump, "
                 f"{len(style['walk'])}u, {len(style['jump'])}u }},")
    L.append("};")
    L.append("")
    L.append("#endif")
    open(OUT, "w").write("\n".join(L) + "\n")
    write_preview(styles)

    for style in styles:
        runs = sum(len(frame[2]) for frame in style["walk"] + style["jump"])
        outlines = sum(len(frame[3]) for frame in style["walk"] + style["jump"])
        print(f"{style['name']}: 12 walk + 6 jump frames, {runs} fill + {outlines} outline runs")
    print("wrote", OUT)
    print("wrote", PREVIEW_OUT)


if __name__ == "__main__":
    main()
