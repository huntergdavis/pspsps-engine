# TV bezel art — spritesheet spec & prompt

Goal: replace the crude procedural bezels with **literal drawn televisions**, one
per fidelity tier, so the fidelity drop reads as travelling back through TV eras.
Same pipeline as the beagle (`docs/ART_BIBLE.md`): drawn art → downsampled →
procedural run-length rects (no VRAM/texture upload, stays in the hardened
no-DMA path). The **cabinet is drawn; the screen area is a transparent hole** the
live game shows through.

## Hard constraints (so it drops straight into the engine)

- **Sheet:** ONE PNG, **3 frames left→right = newest→oldest** (matches fidelity
  3→1): `[ flat-panel LCD ] [ 1990s CRT ] [ 1950s console ]`.
- **Each frame:** a **4:3 canvas** (draw large — at least **640×480 per frame**,
  so 1920×480 total), one television seen **straight-on**, filling the canvas.
- **The screen is a HOLE:** paint the screen area **pure magenta `#FF00FF`** (it
  becomes transparent — the game renders there). Put magenta everywhere outside
  the TV too. True-alpha PNG optional; magenta is the key.
- **Screen hole = centred, at these sizes** (this is locked to the game's
  viewport so the picture lines up — do not change the ratios):
  - **LCD:** screen ≈ **97% × 97%** of the frame (thin bezel).
  - **1990s CRT:** screen ≈ **77% × 77%**, centred.
  - **1950s console:** screen ≈ **60% × 60%**, centred.
- **Style:** flat colour, **no anti-aliasing, no gradients**, hard 1-px edges
  (PS1 look). Keep each TV to a tight palette (≤ ~16 colours). Readable at 1× on
  a CRT; the whole thing will be downsampled to ~320×240.

## The three televisions

1. **Flat-panel LCD (tier 3).** A slim modern monitor: thin near-black bezel,
   subtle brushed dark-grey frame, a tiny power LED (blue or green) bottom-right,
   a small centred brand strip on the bottom chin, optional slim stand foot. Cool
   neutral greys. Minimal and clean.

2. **1990s CRT television (tier 2).** A chunky **beige/grey plastic** set: thick
   cabinet, screen sunk in a **dark recessed bezel with gently rounded corners**;
   a **perforated speaker grille** down one or both side cheeks (or a strip under
   the screen); 2–3 round dials / a row of buttons on the front; a little brand
   badge; a soft power LED. Slightly rounded cabinet corners. That unmistakable
   late-90s TV look.

3. **1950s console television (tier 1).** A **wooden cabinet** set: warm wood
   grain, a **small rounded screen** deep in a bevelled surround; **big round
   bakelite control knobs** (2–4) on the front cheek; a **fabric speaker panel**
   (woven texture) beside/under the screen; short **splayed wooden legs** at the
   bottom; optional **rabbit-ear antenna** on top. Cosy mid-century styling. Draw
   it in warm period colour — the engine can desaturate it for the b&w tier if we
   choose; keep it recognisable either way.

## Delivery & wiring

Drop the sheet in `scratch/` (like the beagle). I'll then:
1. Add a `tools/gen_bezel.py` that slices the 3 frames, downsamples each to the
   on-screen bezel resolution (coarse enough to stay well under the ~2048-prim
   budget — the cabinet is mostly flat, so run-length encodes cheaply), keys out
   magenta (cabinet = runs, screen + outside = transparent), and emits
   `src/core/p3_tv_bezel.h`.
2. Rewire `draw_bezel` to draw the run-length cabinet for the current tier
   instead of the placeholder rects. The viewport sizes stay exactly as approved.
