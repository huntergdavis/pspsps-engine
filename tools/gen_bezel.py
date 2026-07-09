#!/usr/bin/env python3
"""Generate the period-TV bezels from assets/raw/sprites/tv_bezels.png.

The sheet has three televisions (LCD / 90s CRT / 50s console) on a magenta
background, each with a magenta screen hole. We map each TV's screen hole onto
the game's fixed viewport for that tier, fill the cabinet as run-length rects,
paint the area beyond the cabinet black (the TV sits in a void), and leave the
screen hole transparent so the live game shows through.

Output: src/core/p3_tv_bezel.h (run-length rects on a coarse grid + palette).
Dry-run (default) prints boxes/run-counts and writes previews to the scratchpad.

    python3 tools/gen_bezel.py            # dry-run + previews
    python3 tools/gen_bezel.py --write    # also emit the header
"""
import sys
from collections import deque
import numpy as np
from PIL import Image

SHEET = "assets/raw/sprites/tv_bezels.png"
OUT = "src/core/p3_tv_bezel.h"
PREVIEW_DIR = ("/tmp/claude-1000/-home-hunter-workspace-pspsps-engine/"
               "eea52eeb-5e5b-4023-9775-e08cc4df0328/scratchpad")
CELL = 3                 # screen px per bezel grid cell
SCREEN_W, SCREEN_H = 320, 240
MAX_COLORS = 10
# erase the leftover hand/steak blur: the gutter blob + the fingers poking into
# the LCD's right bezel
ERASE_BOXES = [(1145, 0, 1408, 1024), (1040, 300, 1145, 700)]
# paint over the ghost that smeared onto the CRT's left cheek + bulged its screen
PAINT_BOXES = [((1455, 340, 1600, 740), (118, 104, 92))]

# tier -> centred viewport the screen hole maps onto (px on the 320x240 screen)
VIEWPORTS = {      # name: (w, h)  smaller hole -> more cabinet shows, less game.
    "LCD": (286, 214),   # Munchii sits at screen x~130 (CAMERA_LEFT_MARGIN), so
    "CRT": (168, 146),   # centred holes this small still keep him on-screen.
    "FIFTIES": (124, 126),
}
ORDER = ["LCD", "CRT", "FIFTIES"]   # left->right in the sheet
# screen-corner radius (source px); the hole is drawn analytically as a rounded
# rect so ghost junk inside/near the screen can't distort its shape
RADII = {"LCD": 0, "CRT": 95, "FIFTIES": 70}

# The ghost blur breaks the LCD's right bezel so its screen won't auto-detect;
# use the directly-measured screen rect (abs sheet coords).
HOLE_OVERRIDE = {"LCD": (86, 155, 1085, 770)}


def is_mag(a):
    r, g, b, al = a[..., 0], a[..., 1], a[..., 2], a[..., 3]
    return ((r > 180) & (g < 90) & (b > 180)) | (al < 128)


def frames_of(fg, W):
    colhas = fg.any(axis=0)
    bands, i = [], 0
    while i < W:
        if colhas[i]:
            j = i
            while j < W and colhas[j]:
                j += 1
            if j - i > 60:
                bands.append((i, j))
            i = j
        else:
            i += 1
    return sorted(sorted(bands, key=lambda f: f[1] - f[0], reverse=True)[:3])


def hole_box(fg_sub):
    """Interior magenta (the screen) = magenta not flood-reachable from the border."""
    mag = ~fg_sub
    hh, ww = mag.shape
    seen = np.zeros_like(mag, bool)
    dq = deque()
    for x in range(ww):
        for y in (0, hh - 1):
            if mag[y, x] and not seen[y, x]:
                seen[y, x] = True; dq.append((y, x))
    for y in range(hh):
        for x in (0, ww - 1):
            if mag[y, x] and not seen[y, x]:
                seen[y, x] = True; dq.append((y, x))
    while dq:
        cy, cx = dq.popleft()
        for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            ny, nx = cy + dy, cx + dx
            if 0 <= ny < hh and 0 <= nx < ww and mag[ny, nx] and not seen[ny, nx]:
                seen[ny, nx] = True; dq.append((ny, nx))
    interior = mag & ~seen
    ys, xs = np.where(interior)
    return int(xs.min()), int(ys.min()), int(xs.max()) + 1, int(ys.max()) + 1


def main():
    write = "--write" in sys.argv
    im = Image.open(SHEET).convert("RGBA")
    arr = np.asarray(im).copy()
    # erase the ghost blur
    for gx0, gy0, gx1, gy1 in ERASE_BOXES:
        arr[gy0:gy1, gx0:gx1] = (255, 0, 255, 255)
    for (px0, py0, px1, py1), (cr, cg, cb) in PAINT_BOXES:
        arr[py0:py1, px0:px1] = (cr, cg, cb, 255)
    im = Image.fromarray(arr, "RGBA")
    a = np.asarray(im).astype(int)
    H, W, _ = a.shape
    fg = ~is_mag(a)

    frames = frames_of(fg, W)
    if len(frames) != 3:
        sys.exit(f"expected 3 frames, got {len(frames)}: {frames}")

    tvs = {}
    for name, (x0, x1) in zip(ORDER, frames):
        sub = fg[:, x0:x1]
        rows = np.where(sub.any(axis=1))[0]
        y0, y1 = int(rows.min()), int(rows.max()) + 1
        cab = (x0, y0, x1, y1)
        if name in HOLE_OVERRIDE:
            hole = HOLE_OVERRIDE[name]
        else:
            hx0, hy0, hx1, hy1 = hole_box(fg[y0:y1, x0:x1])
            hole = (x0 + hx0, y0 + hy0, x0 + hx1, y0 + hy1)
        tvs[name] = (cab, hole)
        hw, hh = hole[2] - hole[0], hole[3] - hole[1]
        print(f"{name}: cabinet {cab} ({x1-x0}x{y1-y0})  hole {hole} "
              f"({hw}x{hh}, {hw/(x1-x0):.0%}x{hh/(y1-y0):.0%})")

    src = np.asarray(im).astype(int)  # RGBA
    srcH, srcW, _ = src.shape
    gw, gh = SCREEN_W // CELL, SCREEN_H // CELL
    grids = {}            # name -> (gh,gw,4): rgb + tag(0 transp,1 opaque)
    palette_pixels = []
    for name in ORDER:
        (cx0, cy0, cx1, cy1), (ahx0, ahy0, ahx1, ahy1) = tvs[name]
        vw, vh = VIEWPORTS[name]
        vx, vy = (SCREEN_W - vw) // 2, (SCREEN_H - vh) // 2
        sxk = (ahx1 - ahx0) / vw
        syk = (ahy1 - ahy0) / vh
        grid = np.zeros((gh, gw, 4), np.int32)
        for gy in range(gh):
            oy0, oy1 = gy * CELL, (gy + 1) * CELL
            sy0 = ahy0 + (oy0 - vy) * syk
            sy1 = ahy0 + (oy1 - vy) * syk
            cym = (sy0 + sy1) / 2
            for gx in range(gw):
                ox0, ox1 = gx * CELL, (gx + 1) * CELL
                sx0 = ahx0 + (ox0 - vx) * sxk
                sx1 = ahx0 + (ox1 - vx) * sxk
                cxm = (sx0 + sx1) / 2
                if cxm < cx0 or cxm >= cx1 or cym < cy0 or cym >= cy1:
                    grid[gy, gx] = (0, 0, 0, 1)          # surround: black, opaque
                    continue
                # analytic rounded-rect screen hole (immune to ghost junk)
                rad = RADII[name]
                qx = min(max(cxm, ahx0 + rad), ahx1 - rad)
                qy = min(max(cym, ahy0 + rad), ahy1 - rad)
                in_hole = (ahx0 <= cxm < ahx1 and ahy0 <= cym < ahy1 and
                           ((cxm - qx) ** 2 + (cym - qy) ** 2) <= rad * rad)
                if in_hole:
                    grid[gy, gx] = (0, 0, 0, 0)          # transparent screen
                    continue
                # cabinet: area-average the source region (smooths texture)
                rx0 = max(0, int(sx0)); rx1 = min(srcW, max(rx0 + 1, int(sx1) + 1))
                ry0 = max(0, int(sy0)); ry1 = min(srcH, max(ry0 + 1, int(sy1) + 1))
                region = src[ry0:ry1, rx0:rx1]
                m = is_mag(region)
                if m.mean() > 0.6:                        # stray magenta/gap -> void
                    grid[gy, gx] = (0, 0, 0, 1)           # black, opaque
                else:
                    opaque = region[~m][:, :3]
                    col = opaque.mean(0) if len(opaque) else np.array([0, 0, 0])
                    grid[gy, gx] = (int(col[0]), int(col[1]), int(col[2]), 1)
                    palette_pixels.append(tuple(int(v) for v in col))
        grids[name] = grid

    # shared palette (index 0 reserved for pure black surround so it's crisp)
    pix = np.array(palette_pixels, np.uint8).reshape(1, -1, 3)
    pal_img = Image.fromarray(pix, "RGB").quantize(colors=MAX_COLORS - 1, method=Image.MEDIANCUT)
    pal = np.array(pal_img.getpalette()[:(MAX_COLORS - 1) * 3]).reshape(-1, 3).astype(int)
    pal = np.vstack([[0, 0, 0], pal])   # index 0 = black

    def nearest(rgb):
        return int(((pal - np.array(rgb)) ** 2).sum(1).argmin())

    def rgb15(r, g, b):
        return (int(r) >> 3) | ((int(g) >> 3) << 5) | ((int(b) >> 3) << 10)

    runs_by = {}
    for name in ORDER:
        grid = grids[name]
        runs = []
        for gy in range(gh):
            gx = 0
            while gx < gw:
                if grid[gy, gx, 3] == 0:      # transparent
                    gx += 1
                    continue
                ci = nearest(grid[gy, gx, :3])
                x0 = gx
                gx += 1
                while gx < gw and grid[gy, gx, 3] == 1 and nearest(grid[gy, gx, :3]) == ci:
                    gx += 1
                runs.append((gy, x0, gx - x0, ci))
        runs_by[name] = runs
        print(f"{name}: {len(runs)} runs (grid {gw}x{gh}, cell {CELL})")

        # preview: black bg, cabinet colours, cyan 'game' in the hole
        prev = np.zeros((SCREEN_H, SCREEN_W, 3), np.uint8)
        prev[:] = (40, 180, 90)  # bright 'game' fill
        for (ry, rx, rl, ci) in runs:
            c = pal[ci]
            prev[ry*CELL:ry*CELL+CELL, rx*CELL:(rx+rl)*CELL] = c
        Image.fromarray(prev, "RGB").resize((SCREEN_W*2, SCREEN_H*2), Image.NEAREST).save(
            f"{PREVIEW_DIR}/bezel_{name}.png")

    if not write:
        print("dry-run; pass --write to emit", OUT)
        return

    L = ["#ifndef P3_TV_BEZEL_H", "#define P3_TV_BEZEL_H", "",
         "/* Period TV bezels, generated from scratch/tv_bezels.png by",
         " * tools/gen_bezel.py. Run-length rects on a coarse grid (cell = "
         f"{CELL}px). Colour 0 in a run = opaque black surround; the screen hole",
         " * is transparent (omitted). Do not hand-edit. */", "",
         "#include <stdint.h>", "",
         "typedef struct { uint8_t y, x, len, color; } P3BezelRun;",
         "typedef struct { uint16_t run_count; const P3BezelRun *runs; } P3BezelTier;", "",
         f"#define P3_TV_BEZEL_CELL {CELL}",
         f"#define P3_TV_BEZEL_GW {gw}",
         f"#define P3_TV_BEZEL_GH {gh}",
         f"#define P3_TV_BEZEL_COLORS {MAX_COLORS}"]
    palvals = ", ".join(str(rgb15(*pal[i])) for i in range(MAX_COLORS))
    L.append(f"static const uint16_t P3_TV_BEZEL_PALETTE[{MAX_COLORS}] = {{ {palvals} }};")
    L.append("")
    for name in ORDER:
        runs = runs_by[name]
        rr = ", ".join(f"{{{y},{x},{l},{c}}}" for (y, x, l, c) in runs)
        L.append(f"static const P3BezelRun p3_tvb_{name.lower()}[] = {{ {rr} }};")
    L.append("")
    L.append("/* index by (health-1): 0=FIFTIES(t1) 1=CRT(t2) 2=LCD(t3) */")
    ent = []
    for name in ["FIFTIES", "CRT", "LCD"]:
        ent.append(f"{{ {len(runs_by[name])}u, p3_tvb_{name.lower()} }}")
    L.append(f"static const P3BezelTier P3_TV_BEZEL[3] = {{ {', '.join(ent)} }};")
    L.append("")
    L.append("#endif")
    open(OUT, "w").write("\n".join(L) + "\n")
    print("wrote", OUT)


if __name__ == "__main__":
    main()
