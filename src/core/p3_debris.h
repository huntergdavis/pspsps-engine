#ifndef P3_DEBRIS_H
#define P3_DEBRIS_H

/*
 * Cosmetic roof-grit debris for the zoomies runner, simulated by p3_physics
 * (the fixed-point picophysics port — see docs/PHYSICS_CREDITS.md).
 *
 * Coupling is strictly one-way: this module reads the runner's one-shot event
 * flags and world, and never writes runner state. It keeps its own xorshift
 * RNG stream so gameplay RNG sequences (and therefore the replay goldens) are
 * untouched. Everything here is deterministic fixed-point, so host and PS1
 * render identical chips for identical runs.
 */

#include "p3_physics.h"
#include "p3_render.h"
#include "p3_runner.h"

#include <stdint.h>

typedef struct P3Debris {
    P3PhysWorld world;
    uint32_t rng;
    int16_t life[P3_PHYS_MAX_BODIES];   /* ticks remaining per body slot */
    p3_fixed angle[P3_PHYS_MAX_BODIES]; /* integrated spin, for tumble look */
} P3Debris;

/* Clear all chips and (re)seed the debris RNG stream. Call at run start. */
void p3_debris_reset(P3Debris *d, uint64_t seed);

/* Advance one tick: spawn bursts for this tick's runner events, then step
 * the physics world against the runner's course. Call right after
 * p3_runner_step, every gameplay tick. */
void p3_debris_step(P3Debris *d, const P3Runner *r);

/* Push chips as small rects using the runner render adapter's world-to-screen
 * transform. Call after p3_runner_build_render_list. */
void p3_debris_render(const P3Debris *d, const P3Runner *r, P3RenderList *out);

#endif
