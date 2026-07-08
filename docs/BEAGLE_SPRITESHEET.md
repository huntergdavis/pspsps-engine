# Munchii Beagle — Spritesheet Specification (Tier 4 art)

This is the top fidelity tier for the runner (health = 4). The lower tiers are
generated procedurally by the engine from Munchii's ASCII frames on a shared 3px
cell grid (tier 3 = high-res pixel blocks — the original detailed look; tier 2 =
colour text glyphs; tier 1 = black & white text glyphs), all the same on-screen
size. Tier 4 currently reuses the tier-3 pixel look as a placeholder; this sheet
replaces it with real animated art. Proof-of-concept scope: **Munchii running
and jumping only** — power-ups, hurt/idle, etc. come later.

## What the engine needs now

Two animations, matching the runner's states (grounded = walk, airborne = jump):

| Animation | Frames | Purpose | Motion (per frame) |
|-----------|-------:|---------|--------------------|
| `walk`    | 6      | grounded auto-run right | running cycle: 1 contact → 2 push → 3 reach → 4 contact → 5 push → 6 reach; tail wags, ears bounce slightly |
| `jump`    | 6      | airborne arc | 1 gather/crouch → 2 launch (paws lift) → 3 rise (body stretched) → 4 apex (paws tucked/fluttering) → 5 descend → 6 land/absorb |

- The character **always faces right** (the runner never turns around).
- Play both as looping cycles at ~9 fps (the engine advances a frame every ~6
  ticks at 60 Hz); design the cycle to read smoothly at that rate.
- Frame 1 of `walk` should be a clean neutral contact pose (used when standing).

## Character

Munchii is a **beagle** (long-ish body, floppy ears), side profile, cartoon-cute
but readable at small size. Palette matches the engine's `beagle_rgb`:

- **Fur / ears / legs / tail:** warm brown — RGB `(156, 102, 58)` (`#9C663A`)
- **Muzzle / belly / chest blaze:** cream white — RGB `(238, 230, 214)` (`#EEE6D6`)
- **Nose + eyes:** near-black — RGB `(28, 22, 18)` (`#1C1612`)
- One or two darker-brown shading tones and one lighter cream highlight are
  welcome, but keep the **total palette ≤ 16 colours** (see technical rules).

## Technical rules (PS1 target)

- **Frame size:** 48 × 40 px, same canvas for every frame (walk and jump).
- **Sheet layout:** one PNG, a 6-wide × 2-tall grid, **288 × 80 px**:
  - Row 0 (y 0–39): `walk` frames 1–6, left→right.
  - Row 1 (y 40–79): `jump` frames 1–6, left→right.
- **Transparency:** true alpha PNG. Also keep the background a single unused key
  colour (magenta `#FF00FF`) under fully-transparent pixels, so an indexed
  export is trivial.
- **Palette:** ≤ 16 colours total including the transparent key (PS1 uses a
  16-entry 4bpp CLUT). No gradients, no alpha blending — every pixel is fully
  opaque or fully transparent (hard 1-bit edges).
- **No anti-aliasing** against the background; internal shading is fine as flat
  colour bands.
- **Registration:** the character's **feet rest on the bottom edge** of the
  frame and it is **horizontally centred**, identically across all 12 frames
  (the engine bottom-centres the sprite on a 12×16 hitbox). Keep the horizontal
  bob within ±2 px so the run doesn't slide.
- **Silhouette first:** it must read as a running dog even at 1× on a CRT.

## Delivery

- `beagle.png` — the 288 × 80 sheet above.
- Optional: `beagle_palette.png` (the 16-colour strip) if your tool exports it.

The engine will slice it into 48×40 frames by the grid and load it as a 4bpp
textured sprite for tier 4; tiers 3–1 stay procedural.

## Ready-to-paste prompt for a sprite-generation AI

> Create a pixel-art spritesheet of a **beagle dog** for a late-1990s
> PlayStation-style 2D runner. Side profile, always facing **right**, cartoon
> but readable at small size. Colours: warm brown fur `#9C663A`, cream-white
> muzzle/belly `#EEE6D6`, near-black nose and eyes `#1C1612`, plus at most a
> couple of darker-brown shade tones and one cream highlight — **16 colours max
> total**, flat colour only, **no anti-aliasing**, **no gradients**, hard edges,
> fully transparent background (and put magenta `#FF00FF` under the transparent
> area).
>
> Output ONE PNG, **288 × 80 px**, a **6-column × 2-row grid** of **48 × 40 px**
> frames. In every frame the dog's **feet touch the bottom edge** and it is
> **horizontally centred**, with less than 2 px of horizontal drift.
>
> **Row 1 (top) — a 6-frame RUN cycle** facing right: alternating contact/push/
> reach leg poses so it loops smoothly, tail wagging, ears bouncing slightly.
> Frame 1 is a clean neutral standing pose.
>
> **Row 2 (bottom) — a 6-frame JUMP arc** facing right: (1) crouch/gather, (2)
> launch with front paws lifting, (3) rising with the body stretched upward, (4)
> apex with paws tucked, (5) descending, (6) landing and absorbing the impact.
>
> Keep the beagle's proportions and colours identical across all 12 frames so it
> reads as the same character animating. Crisp pixels, no outlines thicker than
> 1 px, no text or UI in the image.
