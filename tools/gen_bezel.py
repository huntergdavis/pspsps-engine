#!/usr/bin/env python3
"""Generate the period-TV bezels from assets/raw/sprites/tv_bezels.png.

The sheet has three televisions (LCD / 90s CRT / 50s console) on a magenta
background, each with a magenta screen hole. We map each TV's screen hole onto
the game's fixed viewport for that tier and emit a full-resolution 320x240 4bpp
(16-colour CLUT) texture per tier, uploaded to VRAM and drawn as a textured quad:
  CLUT index 0 -> 0x0000 = transparent (the screen hole; the live game shows)
  CLUT index 1 -> opaque near-black surround (the TV sits in a void)
  CLUT indices 2..15 -> the shared quantized cabinet palette

Output: src/core/p3_tv_bezel.h. Dry-run (default) writes previews to scratchpad.

    python3 tools/gen_bezel.py            # dry-run + previews
    python3 tools/gen_bezel.py --write    # also emit the header
"""
import sys
import json
from collections import deque
from pathlib import Path
import numpy as np
from PIL import Image, ImageFilter

SHEET = "assets/raw/sprites/tv_bezels.png"
OUT = "src/core/p3_tv_bezel.h"
PREVIEW_DIR = Path("scratch/bezel-previews")
REMOVE_MASKS = {
    "LCD": Path("assets/raw/sprites/tv_bezel_lcd.mask.json"),
    "CRT": Path("assets/raw/sprites/tv_bezel_crt.mask.json"),
    "FIFTIES": Path("assets/raw/sprites/tv_bezel_fifties.mask.json"),
}
SCREEN_W, SCREEN_H = 320, 240
CAB_COLORS = 14          # cabinet palette entries (CLUT 2..15); 0=transp,1=surround
SURROUND = 0x0421        # near-black opaque BGR555 (rgb ~8,8,8)
# Clean the leftover hand/steak blur from the source art:
#  - the gutter blob between the LCD and CRT -> background magenta
ERASE_BOXES = [(1320, 0, 1408, 1024)]
#  - fingers/smear over the CRT's left cheek: clone a clean row straight down
#    over the affected band (x0,y0,x1,y1,src_y).
CLONE_ROWS = [
    (1490, 300, 1556, 745, 270),   # CRT left cheek ONLY (x<screen; screen is overridden)
    (1554, 350, 1746, 720, 300),   # CRT ghost smear across the vertical cheek/screen bezel
]
# The LCD's right edge is missing from the source under the erased ghost. Its
# left bezel is clean and symmetric, so mirror it onto the right side rather
# than stretching a horizontal row into a fake open edge.
MIRROR_COLUMNS = [
    (1279, 1320, 28, 86, 39, 963),
]

# tier -> centred viewport the screen hole maps onto (px on the 320x240 screen).
# Smaller hole -> more cabinet shows. Munchii sits at screen x~130
# (CAMERA_LEFT_MARGIN), so centred holes this small still keep him on-screen.
VIEWPORTS = {"LCD": (270, 139), "CRT": (144, 126), "FIFTIES": (116, 100)}
ORDER = ["LCD", "CRT", "FIFTIES"]
# screen-corner radius (source px); the hole is an analytic rounded rect so ghost
# junk inside/near the screen can't distort its shape
RADII = {"LCD": 0, "CRT": 95, "FIFTIES": 70}
# The ghost breaks the LCD's right bezel so its screen won't auto-detect; use the
# directly-measured screen rect (abs sheet coords).
# Override both the LCD and CRT screen rects to their true measured values so the
# hole mapping is immune to the ghost blur AND to the cheek clone-stamps (the CRT
# screen won't auto-detect once the clone touches its left edge).
HOLE_OVERRIDE = {"LCD": (86, 155, 1279, 770), "CRT": (1746, 230, 2384, 787)}


def is_mag(a):
    r, g, b = a[..., 0], a[..., 1], a[..., 2]
    al = a[..., 3] if a.shape[-1] > 3 else np.full(r.shape, 255)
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


def rgb15(r, g, b):
    return (int(r) >> 3) | ((int(g) >> 3) << 5) | ((int(b) >> 3) << 10)


def load_remove_mask(name):
    path = REMOVE_MASKS.get(name)
    if path is None or not path.exists():
        return []
    data = json.loads(path.read_text(encoding="utf-8"))
    if data.get("version") != 1:
        raise ValueError(f"unsupported review-mask version in {path}")
    if data.get("width") != SCREEN_W or data.get("height") != SCREEN_H:
        raise ValueError(f"review-mask dimensions do not match texture in {path}")
    removed = data.get("removed", [])
    for point in removed:
        if (not isinstance(point, list) or len(point) != 2 or
                not all(isinstance(v, int) and not isinstance(v, bool) for v in point)):
            raise ValueError(f"invalid review-mask coordinate in {path}: {point!r}")
        x, y = point
        if not (0 <= x < SCREEN_W and 0 <= y < SCREEN_H):
            raise ValueError(f"review-mask coordinate outside texture in {path}: {point!r}")
    return removed


def main():
    write = "--write" in sys.argv
    PREVIEW_DIR.mkdir(parents=True, exist_ok=True)
    im = Image.open(SHEET).convert("RGBA")
    arr = np.asarray(im).copy()
    for gx0, gy0, gx1, gy1 in ERASE_BOXES:
        arr[gy0:gy1, gx0:gx1] = (255, 0, 255, 255)
    for x0, y0, x1, y1, sy in CLONE_ROWS:
        arr[y0:y1, x0:x1] = arr[sy:sy + 1, x0:x1]   # clone clean row down the band
    for dx0, dx1, sx0, sx1, y0, y1 in MIRROR_COLUMNS:
        sample_x = np.linspace(sx1 - 1, sx0, dx1 - dx0).round().astype(int)
        arr[y0:y1, dx0:dx1] = arr[y0:y1, sample_x]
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
        print(f"{name}: cabinet {cab}  hole {hole} ({hw}x{hh})")

    # blur slightly to anti-alias the ~4x downscale, then point-sample per pixel
    src = np.asarray(im.filter(ImageFilter.GaussianBlur(1.1))).astype(int)
    # The 1950s cabinet has a hard pixel-art silhouette against the magenta
    # extraction field. Blurring that boundary pulls magenta into the cabinet
    # and creates a false grey/purple fringe along its lower edge. Keep the
    # LCD/CRT antialiasing, but sample Level 1 from the cleaned source directly.
    fifties_arr = np.asarray(im).copy()
    edge = fifties_arr[880:1002, 2735:4106]
    dark_magenta = (
        (edge[..., 0] > 10) &
        (edge[..., 2] > 10) &
        (np.abs(edge[..., 0] - edge[..., 2]) <= 12) &
        (edge[..., 1] <= 15)
    )
    edge[dark_magenta] = (255, 0, 255, 255)
    src_fifties = fifties_arr.astype(int)
    srcH, srcW, _ = src.shape
    oy, ox = np.mgrid[0:SCREEN_H, 0:SCREEN_W]

    tier_masks = {}     # name -> (rgb HxWx3, in_hole, cab_mask)
    cab_pixels = []
    for name in ORDER:
        (cx0, cy0, cx1, cy1), (ahx0, ahy0, ahx1, ahy1) = tvs[name]
        vw, vh = VIEWPORTS[name]
        sxk = (ahx1 - ahx0) / vw   # source px per screen px
        syk = (ahy1 - ahy0) / vh
        # Centre the CABINET on the display, not the hole. The screen hole is
        # off-centre within the CRT/50s cabinets, so hole-centring shifted the
        # whole TV sideways (~20px right). vx/vy are the hole's screen origin,
        # derived so the cabinet bbox lands centred.
        cabw_s = (cx1 - cx0) / sxk
        cabh_s = (cy1 - cy0) / syk
        vx = (SCREEN_W - cabw_s) / 2.0 + (ahx0 - cx0) / sxk
        vy = (SCREEN_H - cabh_s) / 2.0 + (ahy0 - cy0) / syk
        cabx0 = (SCREEN_W - cabw_s) / 2.0
        caby0 = (SCREEN_H - cabh_s) / 2.0
        print(f"  {name}: cabinet screen x[{cabx0:.0f},{cabx0+cabw_s:.0f}] "
              f"y[{caby0:.0f},{caby0+cabh_s:.0f}]  hole x[{vx:.0f},{vx+vw:.0f}]")
        sx = ahx0 + (ox - vx) * sxk
        sy = ahy0 + (oy - vy) * syk
        in_cab = (sx >= cx0) & (sx < cx1) & (sy >= cy0) & (sy < cy1)
        sxi = np.clip(sx, 0, srcW - 1).astype(int)
        syi = np.clip(sy, 0, srcH - 1).astype(int)
        samp = (src_fifties if name == "FIFTIES" else src)[syi, sxi]
        mag = is_mag(samp)
        rad = RADII[name]
        qx = np.clip(sx, ahx0 + rad, ahx1 - rad)
        qy = np.clip(sy, ahy0 + rad, ahy1 - rad)
        in_hole = ((sx >= ahx0) & (sx < ahx1) & (sy >= ahy0) & (sy < ahy1) &
                   ((sx - qx) ** 2 + (sy - qy) ** 2 <= rad * rad))
        cab_mask = in_cab & ~in_hole & ~mag
        rgb = samp[..., :3]
        tier_masks[name] = (rgb, in_hole, cab_mask)
        cab_pixels.append(rgb[cab_mask])

    allc = np.concatenate(cab_pixels, 0).astype(np.uint8).reshape(1, -1, 3)
    palimg = Image.fromarray(allc, "RGB").quantize(colors=CAB_COLORS, method=Image.MEDIANCUT)
    pal = np.array(palimg.getpalette()[:CAB_COLORS * 3]).reshape(-1, 3).astype(int)

    clut = [0, SURROUND]
    for i in range(CAB_COLORS):
        v = rgb15(*pal[i])
        clut.append(v if v != 0 else SURROUND)
    clut_rgb = np.array([[(c & 31) << 3, ((c >> 5) & 31) << 3, ((c >> 10) & 31) << 3] for c in clut])
    gray_edge_indices = np.where(
        (clut_rgb.max(axis=1) - clut_rgb.min(axis=1) <= 32) &
        (clut_rgb.max(axis=1) < 180)
    )[0]

    tex_by = {}
    for name in ORDER:
        rgb, in_hole, cab_mask = tier_masks[name]
        idx = np.ones((SCREEN_H, SCREEN_W), np.uint8)   # 1 = surround
        idx[in_hole] = 0
        cabpx = rgb[cab_mask]
        if len(cabpx):
            d = ((cabpx[:, None, :] - pal[None, :, :]) ** 2).sum(2)
            idx[cab_mask] = d.argmin(1).astype(np.uint8) + 2
        if name == "FIFTIES":
            # Keep the broad automatic cleanup conservative; individual edge
            # pixels are reviewed and persisted through REMOVE_MASKS below.
            lower_edge = oy >= SCREEN_H - 35
            idx[lower_edge & np.isin(idx, gray_edge_indices)] = 1
        if name == "CRT":
            # The source has a broken near-black row immediately above the
            # screen opening. It visually merges into the game sky; retain the
            # rounded corners, but make the central top frame a clean line.
            top = int(np.where(in_hole.any(axis=1))[0].min())
            top_x = np.where(in_hole[top])[0]
            neutral = np.where(
                (clut_rgb.max(axis=1) - clut_rgb.min(axis=1) <= 32) &
                (clut_rgb.max(axis=1) >= 64) &
                (clut_rgb.max(axis=1) <= 112)
            )[0]
            frame_index = neutral[np.abs(clut_rgb[neutral].max(axis=1) - 80).argmin()]
            top_frame = ((oy >= top - 2) & (oy < top) &
                         (ox >= top_x.min()) & (ox <= top_x.max()))
            idx[top_frame] = frame_index
        removed = load_remove_mask(name)
        if removed:
            mx = np.fromiter((point[0] for point in removed), dtype=np.intp)
            my = np.fromiter((point[1] for point in removed), dtype=np.intp)
            idx[my, mx] = 1
            print(f"{name}: applied {len(removed)} reviewed pixel removals")
        # pack 4bpp: 4 texels per 16-bit word, first texel in the low nibble
        p = idx.reshape(SCREEN_H, SCREEN_W // 4, 4).astype(np.uint16)
        words = p[..., 0] | (p[..., 1] << 4) | (p[..., 2] << 8) | (p[..., 3] << 12)
        tex_by[name] = words.reshape(-1)
        # preview
        prev = np.full((SCREEN_H, SCREEN_W, 3), (40, 180, 90), np.uint8)
        for v in range(1, 16):
            prev[idx == v] = clut_rgb[v]
        Image.fromarray(prev, "RGB").resize((SCREEN_W * 2, SCREEN_H * 2), Image.NEAREST).save(
            PREVIEW_DIR / f"bezel_{name}.png")
        print(f"{name}: texture {SCREEN_W}x{SCREEN_H} 4bpp ({len(tex_by[name])} words)")

    if not write:
        print("dry-run; pass --write to emit", OUT)
        return

    words_per = (SCREEN_W // 4) * SCREEN_H
    L = ["#ifndef P3_TV_BEZEL_H", "#define P3_TV_BEZEL_H", "",
         "/* Period TV bezels, generated from assets/raw/sprites/tv_bezels.png by",
         " * tools/gen_bezel.py. Full-res 320x240 4bpp textures + a shared 16-entry",
         " * CLUT (index 0 transparent = screen hole, 1 = surround, 2-15 = cabinet).",
         " * Uploaded to VRAM and drawn as textured quads. Do not hand-edit. */", "",
         "#include <stdint.h>", "",
         f"#define P3_TV_BEZEL_TEX_W {SCREEN_W}",
         f"#define P3_TV_BEZEL_TEX_H {SCREEN_H}",
         f"#define P3_TV_BEZEL_TEX_WORDS {words_per}  /* 4bpp: W/4 * H */", ""]
    L.append(f"static const uint16_t P3_TV_BEZEL_CLUT[16] = {{ {', '.join(str(c) for c in clut)} }};")
    L.append("")
    for name in ORDER:
        vals = ",".join(str(int(w)) for w in tex_by[name])
        L.append(f"static const uint16_t p3_tvb_tex_{name.lower()}[{words_per}] = {{ {vals} }};")
    L.append("")
    L.append("/* index by (health-1): 0=FIFTIES(t1) 1=CRT(t2) 2=LCD(t3) */")
    ent = ", ".join(f"p3_tvb_tex_{n.lower()}" for n in ["FIFTIES", "CRT", "LCD"])
    L.append(f"static const uint16_t *const P3_TV_BEZEL_TEX[3] = {{ {ent} }};")
    L.append("")
    L.append("#endif")
    open(OUT, "w").write("\n".join(L) + "\n")
    print("wrote", OUT)


if __name__ == "__main__":
    main()
