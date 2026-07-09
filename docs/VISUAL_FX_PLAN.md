# Zoomies visual FX plan (phase 2+)

Status: **planning**. Phase 1 (period bezels) has shipped — the display "travels
back through TV eras" as fidelity drops; see `draw_bezel` in
`src/core/p3_runner_render.c`. This doc plans what comes after.

## Two separate layers — do NOT conflate them

The "old-TV feel + juice" work is really two independent systems. Keeping them
separate is a deliberate architectural decision (see the discussion that
prompted this doc).

### A. Object transform layer — character/model level

Per-entity **transform + animation**: fixed-point scale, pixel offset, anchor
(and later squash/stretch). Driven by **gameplay events**. Lives in the
deterministic sim core, so it is replay-safe and host-testable.

- First use: **gold star → Munchii grows to fill the screen, shrinks tiny, then
  eases back to normal over ~2 s.** One keyframed curve on his transform.
- **Why object-level, not the effects layer:** it is tied to a specific object
  and a game event, it can interact with logic, and it must be deterministic
  (shared core). The screen-effects layer is display-space and object-agnostic;
  mixing them couples unrelated concerns and breaks determinism.
- **Programmatic shape:** each drawable carries an optional transform
  `{scale (p3_fixed), dx, dy, anchor}` plus a small animation `{timer, duration,
  curve}`. `p3_runner_step` advances the animation in fixed point; the renderer
  applies the transform when emitting the sprite's run-length rects (multiply
  `x/len/y/h` by scale about the anchor — cheap, no VRAM/DMA).
- **Anchor** = feet-centre, so Munchii grows *in place* on the roof rather than
  from a corner.
- **Data plumbing:** add `scale`/`offset` to the sprite render command (or a
  small per-entity FX struct in the sim that the render list reads). Keep the
  authored animation curves in the core.
- **Reusable for:** pickup pops, hit squash + knockback, spawn/despawn, future
  boss scaling, etc.

### B. Screen effects layer — display/CRT level

Screen-space post / overlay, tied to fidelity/era (pairs with the bezels).
Object-agnostic. Scales with how far "back in time" we are (fidelity 3 → 1):

- scanlines (subtle → heavy)
- static / snow / noise (none → constant grain + occasional bursts)
- simulated low resolution (chunkier effective pixels)
- curvature / vignette / soft-focus fuzz (barrel edges)
- artifacts / blips / vertical roll / horizontal tearing by the 1950s set

**PS1 implementation options to evaluate** (favour the procedural ones to stay in
the hardened no-DMA path from `HARDWARE_HARDENING.md`): procedural overlay
rects/patterns for scanlines & static; an additive/subtractive mask; framebuffer
curve only if the budget clearly allows.

## Character gags & set dressing (parking lot)

Ideas that ride on the systems above; not scheduled yet.

- **The steak lure.** An animated hand dangling a steak just *ahead* of Munchii —
  the funny, diegetic reason he never stops running. Because Munchii is
  screen-locked (fixed screen x ≈ 96), the hand+steak is a **fixed screen-space
  foreground sprite** that bobs/waves on a loop a bit to his right; the camera
  and world scroll past behind it. Own animated object (reuses the transform +
  animation system in §A). Start with a simple wave loop; later add reactions
  (steak yanked away on a near-miss, swapped props, etc.) and effects for comedy.
  It also visually anchors *why* the fidelity/health matters — keep chasing.

## Sequencing

1. **(done)** Period bezels.
2. **Object transform layer** + gold-star grow/shrink as its first client.
3. **Screen effects layer**, tier by tier — scanlines/static first, artifacts last.

## Constraints

- **Determinism:** object transforms/animations run in the sim core (fixed
  point), never renderer-only, so replays and host tests stay valid.
- **No-DMA:** all effects procedural (rects/patterns), per `HARDWARE_HARDENING.md`.
- **Budget:** 320×240; ~512 render commands / ~2048 prims per frame — effects
  must fit inside it (the bezel already accounts for ~20 commands).
