#!/usr/bin/env python3
"""Generate every Munchii fidelity tier from the commissioned beagle sheet.

The high-res beagle is the single source of truth ("gold standard"); all four
tiers are derived from it so they share his silhouette:

  tier 4 (sprite)      : fine run-length art, full 15-colour palette
  tier 3 (pixels)      : a coarse cell grid, each cell a solid colour block
  tier 2 (colour text) : the same coarse grid, each cell a 3x3 glyph in colour
  tier 1 (b&w text)    : the same coarse grid, each cell a 3x3 glyph in white

Reads assets/raw/sprites/munchii_beagle_sheet.png (6x2 grid: row 0 = 6 walk,
row 1 = 6 jump; magenta/transparent background) and emits
src/core/p3_munchii_sprite.h. Regenerate after replacing the sheet:

    python3 tools/gen_munchii_sprite.py
"""
import sys
import numpy as np
from PIL import Image

SHEET = "assets/raw/sprites/munchii_beagle_sheet.png"
OUT = "src/core/p3_munchii_sprite.h"
TARGET_WALK_H = 26   # on-screen height (px) of the standing/walking beagle (tier 4)
MAX_COLORS = 15      # palette entries 1..15; index 0 is transparent
COARSE_CELL = 3      # px per coarse cell (tiers 1-3); glyphs are 3x3 to match


def is_bg(a):
    r, g, b, al = a[..., 0].astype(int), a[..., 1].astype(int), a[..., 2].astype(int), a[..., 3].astype(int)
    return ((r > 200) & (g < 70) & (b > 200)) | (al < 128)


def detect_frames(fg, W, y0, y1):
    sub = fg[y0:y1]
    colhas = sub.any(axis=0)
    frames, i = [], 0
    while i < W:
        if colhas[i]:
            j = i
            while j < W and colhas[j]:
                j += 1
            rows = np.where(sub[:, i:j].any(axis=1))[0]
            frames.append((i, j, y0 + rows.min(), y0 + rows.max() + 1))
            i = j
        else:
            i += 1
    return frames


def rgb15(r, g, b):
    return (int(r) >> 3) | ((int(g) >> 3) << 5) | ((int(b) >> 3) << 10)


def ramp_char(lum):
    if lum > 190:
        return '.'
    if lum > 120:
        return ':'
    if lum > 70:
        return 'o'
    return '#'


def main():
    im = Image.open(SHEET).convert("RGBA")
    a = np.asarray(im)
    H, W, _ = a.shape
    fg = ~is_bg(a)
    top = detect_frames(fg, W, 0, H // 2)
    bot = detect_frames(fg, W, H // 2, H)
    # Any frame count per row is fine (walk on top, jump on bottom) — a denser,
    # higher-frame sheet drops in without code changes; the counts are emitted.
    if not top or not bot:
        sys.exit(f"need frames in both rows, got {len(top)}+{len(bot)}")
    print(f"detected {len(top)} walk + {len(bot)} jump frames")

    scale = TARGET_WALK_H / max(y1 - y0 for _, _, y0, y1 in top)

    def crop_clean(fr):
        x0, x1, y0, y1 = fr
        c = np.asarray(im.crop((x0, y0, x1, y1))).copy()
        c[is_bg(c)] = (0, 0, 0, 0)
        return Image.fromarray(c, "RGBA")

    def fine(fr):
        crop = crop_clean(fr)
        return np.asarray(crop.resize((max(1, round(crop.width * scale)),
                                       max(1, round(crop.height * scale))), Image.LANCZOS))

    walk = [fine(f) for f in top]
    jump = [fine(f) for f in bot]
    allf = walk + jump

    # Shared 15-colour palette from every opaque pixel.
    pix = np.concatenate([f[f[..., 3] >= 128][:, :3] for f in allf], axis=0)
    pal_img = Image.fromarray(pix.reshape(1, -1, 3).astype(np.uint8), "RGB").quantize(colors=MAX_COLORS, method=Image.MEDIANCUT)
    pal = np.asarray(pal_img.getpalette()[:MAX_COLORS * 3]).reshape(-1, 3).astype(int)

    def nearest(rgb):
        return int(((pal - rgb.astype(int)) ** 2).sum(axis=1).argmin()) + 1

    # tier 4: fine run-length rows.
    def rle(f):
        h, w = f.shape[:2]
        runs = []
        for y in range(h):
            x = 0
            while x < w:
                if f[y, x, 3] < 128:
                    x += 1
                    continue
                idx = nearest(f[y, x, :3])
                x0 = x
                x += 1
                while x < w and f[y, x, 3] >= 128 and nearest(f[y, x, :3]) == idx:
                    x += 1
                runs.append((y, x0, x - x0, idx))
        return w, h, runs

    # tiers 1-3: a coarse cell grid derived from the same frame.
    def coarse(fr):
        crop = crop_clean(fr)
        gw = max(6, round(crop.width * scale / COARSE_CELL))
        gh = max(6, round(crop.height * scale / COARSE_CELL))
        small = np.asarray(crop.resize((gw, gh), Image.LANCZOS))
        cells = []
        for y in range(gh):
            for x in range(gw):
                px = small[y, x]
                if px[3] < 110:
                    continue
                lum = int(0.3 * px[0] + 0.59 * px[1] + 0.11 * px[2])
                cells.append((y, x, ramp_char(lum), nearest(px[:3])))
        return gw, gh, cells

    frames = {}
    for name, arr, src in (("WALK", walk, top), ("JUMP", jump, bot)):
        for i, (f, fr) in enumerate(zip(arr, src)):
            frames[(name, i)] = (rle(f), coarse(fr))

    L = []
    L.append("#ifndef P3_MUNCHII_SPRITE_H")
    L.append("#define P3_MUNCHII_SPRITE_H")
    L.append("")
    L.append("/* All Munchii fidelity tiers, generated from")
    L.append(" * assets/raw/sprites/munchii_beagle_sheet.png by tools/gen_munchii_sprite.py.")
    L.append(" * tier 4 = fine runs; tiers 3/2/1 = the coarse cell grid (block / colour")
    L.append(" * glyph / b&w glyph). Do not hand-edit. */")
    L.append("")
    L.append("#include <stdint.h>")
    L.append("")
    L.append("typedef struct { uint8_t y, x, len, color; } P3MunchiiRun;")
    L.append("typedef struct { uint8_t y, x, ch, color; } P3MunchiiCell;")
    L.append("typedef struct { uint8_t w, h; uint16_t run_count; const P3MunchiiRun *runs;")
    L.append("                 uint8_t gw, gh; uint16_t cell_count; const P3MunchiiCell *cells; } P3MunchiiSprFrame;")
    L.append("")
    L.append(f"#define P3_MUNCHII_SPR_COLORS {MAX_COLORS + 1}u")
    palvals = ["0"] + [str(rgb15(*pal[i])) for i in range(MAX_COLORS)]
    L.append(f"static const uint16_t P3_MUNCHII_SPR_PALETTE[{MAX_COLORS + 1}] = {{ {', '.join(palvals)} }};")
    L.append("")
    for (name, i), ((w, h, runs), (gw, gh, cells)) in frames.items():
        rr = ", ".join(f"{{{y},{x},{l},{c}}}" for (y, x, l, c) in runs)
        cc = ", ".join(f"{{{y},{x},{ord(ch)},{c}}}" for (y, x, ch, c) in cells)
        L.append(f"static const P3MunchiiRun p3_ms_{name.lower()}{i}_r[] = {{ {rr} }};")
        L.append(f"static const P3MunchiiCell p3_ms_{name.lower()}{i}_c[] = {{ {cc} }};")
    L.append("")
    for anim in ("WALK", "JUMP"):
        n = sum(1 for (nm, _) in frames if nm == anim)
        ent = []
        for i in range(n):
            (w, h, runs), (gw, gh, cells) = frames[(anim, i)]
            ent.append(f"{{ {w},{h},{len(runs)}u,p3_ms_{anim.lower()}{i}_r, {gw},{gh},{len(cells)}u,p3_ms_{anim.lower()}{i}_c }}")
        L.append(f"static const P3MunchiiSprFrame P3_MUNCHII_SPR_{anim}[{n}] = {{ {', '.join(ent)} }};")
        L.append(f"#define P3_MUNCHII_SPR_{anim}_FRAMES {n}u")
    L.append("")
    L.append("#endif")
    open(OUT, "w").write("\n".join(L) + "\n")
    tr = sum(len(r) for (_, _, r), _ in frames.values())
    tc = sum(len(c) for _, (_, _, c) in frames.values())
    print(f"wrote {OUT}: {len(frames)} frames, {tr} runs, {tc} cells; "
          f"fine walk {walk[0].shape[1]}x{walk[0].shape[0]}, coarse {frames[('WALK',0)][1][0]}x{frames[('WALK',0)][1][1]}")


if __name__ == "__main__":
    main()
