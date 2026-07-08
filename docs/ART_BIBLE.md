# pspsps Art Bible

The reference for how art is made and wired into the engine. New sprite art (the
player, power-ups, hazards, NPCs) should follow this pattern — it produced the
Munchii beagle, which is the quality bar.

## 1. One high-res sprite is the gold standard; the engine derives the rest

Every character is drawn ONCE as a high-resolution animated spritesheet. The
engine derives all four fidelity tiers from that single source, so a character
looks like itself at every tier — same silhouette, same size, same animation.
Never hand-author the lower tiers separately (that gave us a beagle at tier 4
and an unrelated dachshund below).

## 2. The fidelity ladder (health IS the graphics)

Health 4→1 maps to render tier 3→0. All tiers are the same on-screen size (the
sprite must not resize as it degrades):

| Health | Tier | Look | Source |
|-------:|------|------|--------|
| 4 | sprite | full high-res art, ~15-colour palette | fine run-length rows |
| 3 | pixels | coarse cell grid, solid colour blocks | coarse grid (3px cells) |
| 2 | colour text | same grid, each cell a 3×3 glyph in its colour | coarse grid |
| 1 | b&w text | same grid, each cell a 3×3 glyph in white | coarse grid |

Text tiers use the SAME 3px cell as the pixel tier — glyph vs block is the only
difference, so size is identical. The ramp glyph per cell is chosen by luma
(light→`.`, →`:`, →`o`, dark→`#`).

## 3. Spritesheet spec (the template for ALL future art)

- **Grid:** columns = animation frames, rows = animations. Row 0 = walk/run,
  row 1 = jump. Add rows for more animations later (idle, hurt, power-up).
- **Background:** magenta `#FF00FF` under transparent; true alpha PNG.
- **Palette:** ≤ 16 colours total, flat colour, **no anti-aliasing / no
  gradients**, hard 1-bit edges (PS1 look). Character palette anchors: keep a
  consistent identity (Munchii = warm brown `#9C663A` fur, cream `#EEE6D6`
  muzzle/belly, near-black `#1C1612` nose/eyes).
- **Registration:** every frame, **feet on the bottom edge, horizontally
  centred**, < 2 px drift. One shared scale across all frames (the dog is one
  size; only the pose changes). Always faces **right**.
- **Silhouette first:** must read at 1× on a CRT.
- **Delivery:** one PNG sheet. Drop it in `assets/raw/sprites/`.

The canonical, ready-to-paste prompt lives in `BEAGLE_SPRITESHEET.md`; copy and
adapt it for new characters (keep every constraint above).

## 4. Pipeline

`tools/gen_munchii_sprite.py` reads the sheet, auto-detects frames per row (any
count — see §5), downscales by one shared factor, quantizes to the shared
palette, and emits `src/core/p3_munchii_sprite.h` (fine runs + coarse grid). The
renderer draws it procedurally (solid rects, no VRAM/texture upload), so it stays
inside the hardened no-DMA path. Regenerate with `python3
tools/gen_munchii_sprite.py` after replacing a sheet.

## 5. Frame count — the PS1 can take far more, so use it

Read: **more animation frames are essentially free at render time.** The engine
draws only the CURRENT frame each tick (~350 rects for the tier-4 beagle), a cost
independent of how many frames the animation has. The only cost of more frames is
data size: ~1.6 KB per frame (fine runs + coarse grid). The current 6+6 frames
add ~18 KB; going to 12+12 or even 24+24 is ~40–75 KB, trivial against the PS1's
2 MB RAM. There is no VRAM limit either, because we render procedurally.

So the 6-frame cycles are a floor, not a ceiling. For hand-drawn smoothness,
**12–16 frames per animation** is the sweet spot (PS1-era games often ran
8–15-frame cycles). The pipeline is already frame-count-agnostic: a denser sheet
drops in with no code change (the generator emits the detected counts, the
renderer honours them). When a higher-frame sheet lands, tune the animation rate
(the `frame_counter / N` divisor in `draw_munchii_tier`) to hold ~12–15 fps so
the extra frames read as smoother motion rather than a slower cycle.

### Prompt: 24-frame Munchii (drop-in replacement)

> Create a pixel-art spritesheet of a **beagle dog** for a late-1990s
> PlayStation-style 2D runner. Side profile, always facing **right**, cartoon
> but readable at small size. Colours: warm brown fur `#9C663A`, cream-white
> muzzle/belly `#EEE6D6`, near-black nose and eyes `#1C1612`, plus at most a
> couple of darker-brown shade tones and one cream highlight — **16 colours max
> total**, flat colour only, **no anti-aliasing**, **no gradients**, hard edges,
> fully transparent background (and put magenta `#FF00FF` under the transparent
> area).
>
> Output ONE PNG: a **24-column × 2-row grid** of equal-size frames (row 0 on
> top, row 1 below). Every frame uses the same canvas, and in every frame the
> dog's **feet touch the bottom edge**, it is **horizontally centred**, and its
> size and proportions are identical — only the pose changes, with less than
> 2 px of horizontal drift. Draw the frames large and detailed (at least
> 96 × 80 px per frame); crisp pixels, outlines no thicker than 1 px, no text or
> UI anywhere in the image.
>
> **Row 0 (top) — a 24-frame RUN cycle that loops seamlessly.** A full gait
> built from the classic key poses (contact → down → passing → up) for one leg
> pair, then the mirrored key poses for the other, with **three in-between
> frames between each key pose** so the legs and body flow continuously and
> never snap. The tail wags and the ears bounce with a slight lag behind the
> body. Frame 1 is a clean neutral contact pose.
>
> **Row 1 (bottom) — a 24-frame JUMP arc**, richly in-betweened: anticipation /
> crouch (≈frames 1–4), launch and push-off with the front paws lifting (≈5–8),
> rising with the body stretched upward (≈9–12), apex float with paws tucked
> (≈13–15), descent (≈16–20), and a squash-and-recover landing (≈21–24). Smooth
> in-betweens throughout so the arc reads as fluid motion.
>
> Keep the beagle's proportions, colours, and size identical across all 48
> frames so it reads as the same character animating.
