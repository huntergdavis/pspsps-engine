#!/usr/bin/env python3
"""Generate the tier-4 Munchii sprite asset from the commissioned beagle sheet.

Reads assets/raw/sprites/munchii_beagle_sheet.png (a 6x2 grid: row 0 = 6 walk
frames, row 1 = 6 jump frames, magenta/transparent background), auto-detects the
12 frames, downscales them by a single shared factor to a PS1-appropriate size,
quantizes to a shared <=15-colour palette (+ transparent), and emits
src/core/p3_munchii_sprite.h as run-length data the renderer draws procedurally
(no VRAM/texture upload). Regenerate after replacing the sheet:

    python3 tools/gen_munchii_sprite.py
"""
import sys
import numpy as np
from PIL import Image

SHEET = "assets/raw/sprites/munchii_beagle_sheet.png"
OUT = "src/core/p3_munchii_sprite.h"
TARGET_WALK_H = 26   # on-screen height (px) of the standing/walking beagle
MAX_COLORS = 15      # palette entries 1..15; index 0 is transparent


def is_bg(a):
    r, g, b, al = a[..., 0].astype(int), a[..., 1].astype(int), a[..., 2].astype(int), a[..., 3].astype(int)
    return ((r > 200) & (g < 70) & (b > 200)) | (al < 128)


def detect_frames(fg, W, y0, y1):
    sub = fg[y0:y1]
    colhas = sub.any(axis=0)
    frames = []
    i = 0
    while i < W:
        if colhas[i]:
            j = i
            while j < W and colhas[j]:
                j += 1
            block = sub[:, i:j]
            rows = np.where(block.any(axis=1))[0]
            frames.append((i, j, y0 + rows.min(), y0 + rows.max() + 1))
            i = j
        else:
            i += 1
    return frames


def rgb15(r, g, b):
    return (r >> 3) | ((g >> 3) << 5) | ((b >> 3) << 10)


def main():
    im = Image.open(SHEET).convert("RGBA")
    a = np.asarray(im)
    H, W, _ = a.shape
    fg = ~is_bg(a)
    top = detect_frames(fg, W, 0, H // 2)
    bot = detect_frames(fg, W, H // 2, H)
    if len(top) != 6 or len(bot) != 6:
        sys.exit(f"expected 6+6 frames, got {len(top)}+{len(bot)}")

    ref_h = max(y1 - y0 for _, _, y0, y1 in top)
    scale = TARGET_WALK_H / ref_h

    # Crop + resize every frame with the SAME factor so the dog stays one size.
    def prep(fr):
        x0, x1, y0, y1 = fr
        crop = im.crop((x0, y0, x1, y1))
        # bg -> fully transparent so LANCZOS doesn't bleed magenta into edges
        c = np.asarray(crop).copy()
        c[is_bg(c)] = (0, 0, 0, 0)
        crop = Image.fromarray(c, "RGBA")
        w = max(1, round(crop.width * scale))
        h = max(1, round(crop.height * scale))
        return np.asarray(crop.resize((w, h), Image.LANCZOS))

    walk = [prep(f) for f in top]
    jump = [prep(f) for f in bot]
    allf = walk + jump

    # Shared palette from every opaque pixel across all frames.
    pix = []
    for f in allf:
        op = f[..., 3] >= 128
        pix.append(f[op][:, :3])
    pix = np.concatenate(pix, axis=0)
    pal_img = Image.fromarray(pix.reshape(1, -1, 3).astype(np.uint8), "RGB").quantize(colors=MAX_COLORS, method=Image.MEDIANCUT)
    pal = np.asarray(pal_img.getpalette()[:MAX_COLORS * 3]).reshape(-1, 3)

    def nearest(rgb):
        d = ((pal.astype(int) - rgb.astype(int)) ** 2).sum(axis=1)
        return int(d.argmin()) + 1  # palette index 1..MAX_COLORS

    # Run-length encode each frame: opaque horizontal spans of one palette index.
    def rle(f):
        h, w = f.shape[0], f.shape[1]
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

    frames = [(name, i, rle(f)) for name, arr in (("WALK", walk), ("JUMP", jump)) for i, f in enumerate(arr)]

    lines = []
    lines.append("#ifndef P3_MUNCHII_SPRITE_H")
    lines.append("#define P3_MUNCHII_SPRITE_H")
    lines.append("")
    lines.append("/* Tier-4 Munchii beagle sprite, generated from")
    lines.append(" * assets/raw/sprites/munchii_beagle_sheet.png by tools/gen_munchii_sprite.py.")
    lines.append(" * Run-length rows (drawn as solid rects, no texture upload). Do not hand-edit. */")
    lines.append("")
    lines.append("#include <stdint.h>")
    lines.append("")
    lines.append("typedef struct { uint8_t y, x, len, color; } P3MunchiiRun;")
    lines.append("typedef struct { uint8_t w, h; uint16_t run_count; const P3MunchiiRun *runs; } P3MunchiiSprFrame;")
    lines.append("")
    lines.append(f"#define P3_MUNCHII_SPR_COLORS {MAX_COLORS + 1}u")
    palvals = ["0"] + [str(rgb15(*pal[i])) for i in range(MAX_COLORS)]
    lines.append(f"static const uint16_t P3_MUNCHII_SPR_PALETTE[{MAX_COLORS + 1}] = {{ {', '.join(palvals)} }};")
    lines.append("")
    for name, i, (w, h, runs) in frames:
        arr = ", ".join(f"{{{y},{x},{l},{c}}}" for (y, x, l, c) in runs)
        lines.append(f"static const P3MunchiiRun p3_ms_{name.lower()}{i}[] = {{ {arr} }};")
    lines.append("")
    for anim, arr in (("WALK", walk), ("JUMP", jump)):
        n = len(arr)
        entries = []
        for i in range(n):
            w, h, runs = dict(((nm, ii), r) for nm, ii, r in frames)[(anim, i)]
            entries.append(f"{{ {w}, {h}, {len(runs)}u, p3_ms_{anim.lower()}{i} }}")
        lines.append(f"static const P3MunchiiSprFrame P3_MUNCHII_SPR_{anim}[{n}] = {{ {', '.join(entries)} }};")
    lines.append(f"#define P3_MUNCHII_SPR_WALK_FRAMES {len(walk)}u")
    lines.append(f"#define P3_MUNCHII_SPR_JUMP_FRAMES {len(jump)}u")
    lines.append("")
    lines.append("#endif")
    open(OUT, "w").write("\n".join(lines) + "\n")
    total = sum(len(r) for _, _, (_, _, r) in frames)
    print(f"wrote {OUT}: {len(frames)} frames, {total} runs, "
          f"walk {walk[0].shape[1]}x{walk[0].shape[0]}, {MAX_COLORS} colours")


if __name__ == "__main__":
    main()
