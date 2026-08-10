# Physics credits and provenance

Zoomies' debris system (the roof-grit chips kicked up by landings, air jumps,
and hits) is simulated by `src/core/p3_physics.c`, a fixed-point 2D port of a
subset of **picophysics**.

## picophysics

- Project: **picophysics**, a small physics engine for low-power consoles,
  originally built for the N64 port of *Driving Strikers*.
- Author: **Kazade (Luke Benstead)**.
- Source: <https://gitlab.com/Kazade/picophysics/>
- License: released by the author into the **public domain (CC0)** (stated in
  the `picophysics.h` header preamble). No attribution is required; this file
  exists because credit is deserved anyway.
- Support the author: [ko-fi.com/kazade](https://ko-fi.com/kazade) ·
  [patreon.com/kazade](https://www.patreon.com/kazade)

## What was ported

The upstream library is a 3D floating-point rigid-body engine. The PS1 has no
FPU and this engine's simulation core must be bit-exact between the host test
harness and the console (see `src/core/p3_fixed.h`), so `p3_physics` is a
reduced port rather than a vendored copy:

- **Taken from picophysics** (algorithm-for-algorithm):
  semi-implicit Euler integration with `1 - damping*dt` linear damping
  (`pp_integrate_forces` / `pp_integrate_velocities`); the impulse contact
  solver with restitution, its low-speed bounce cutoff, and its
  speculative-contact bias that brakes fast movers onto surfaces instead of
  letting them tunnel (`pp_solve_velocities`); Coulomb friction clamped to
  `u*J`, including the spin it induces (the friction block of
  `pp_solve_velocities`); iterative positional correction with slop
  (`pp_solve_positions`).
- **Changed for zoomies**: 2D instead of 3D (the contact cross products
  collapse to scalars; for circles the normal impulse provably has no angular
  term); circle bodies only; the static world is the runner's solid-tile
  course instead of triangle soup; all math is `p3_fixed` integer fixed-point
  (FP=256) with a bit-exact integer square root, so host and PS1 goldens
  match; statically allocated body pool (upstream's design, kept).
- **Not ported**: boxes, composite bodies, SAT manifolds, constraints,
  raycasts, the 3D inertia tensor machinery.

Debris is strictly cosmetic: it reads runner events and world geometry, has
its own RNG stream, and can never affect gameplay state (enforced by
`test_debris_determinism_and_isolation` in `tests/runner/test_runner_main.c`).

## In-game credit

The credits roll (title screen → CREDITS) lists picophysics under
"DEBRIS PHYSICS".
