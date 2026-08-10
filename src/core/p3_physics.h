#ifndef P3_PHYSICS_H
#define P3_PHYSICS_H

/*
 * p3_physics — deterministic 2D rigid-circle dynamics for cosmetic debris.
 *
 * This is a fixed-point (p3_fixed, FP=256) 2D port of a subset of
 * "picophysics" by Kazade (Luke Benstead), https://gitlab.com/Kazade/picophysics,
 * released by its author into the public domain (CC0). The ported pieces are
 * the parts of its solver that give small objects believable motion:
 *
 *   - semi-implicit Euler integration with linear/angular damping
 *     (pp_integrate_forces / pp_integrate_velocities)
 *   - impulse contact solve with restitution, a low-speed bounce cutoff,
 *     and a speculative-contact bias so fast movers land on surfaces
 *     instead of tunnelling (pp_solve_velocities)
 *   - Coulomb friction clamped to u*J, which is what makes chips roll and
 *     tumble instead of sliding (pp_solve_velocities friction block)
 *   - iterative positional correction with slop (pp_solve_positions)
 *
 * Differences from upstream: 2D instead of 3D (contact cross products
 * collapse to scalars), circle bodies only, the static world is the course
 * tile grid instead of triangles, and every quantity is integer fixed-point
 * so host and PS1 simulate bit-identically (see p3_fixed.h). Bodies here can
 * never affect gameplay state: coupling is strictly one-way.
 *
 * Full attribution and license notes: docs/PHYSICS_CREDITS.md.
 */

#include "p3_fixed.h"
#include "p3_runner.h"

#include <stdint.h>

#define P3_PHYS_MAX_BODIES 16

typedef struct P3PhysBody {
    p3_fixed x;        /* px, body centre */
    p3_fixed y;
    p3_fixed vx;       /* px/s */
    p3_fixed vy;
    p3_fixed spin;     /* angular velocity, half-turns/s in FP (sign = direction) */
    p3_fixed radius;   /* px */
    p3_fixed inv_mass; /* 1/mass; P3_FP_ONE for unit mass. Never zero here. */
    p3_fixed inv_inertia; /* precomputed 2*inv_mass/radius^2 (solid disc) */
    p3_fixed bounce;   /* restitution, 0..P3_FP_ONE */
    p3_fixed friction; /* Coulomb u, 0..P3_FP_ONE */
    p3_fixed damping;  /* linear damping per second, 0..P3_FP_ONE */
    uint8_t alive;
} P3PhysBody;

typedef struct P3PhysWorld {
    P3PhysBody bodies[P3_PHYS_MAX_BODIES];
} P3PhysWorld;

/* Kill every body. Zero-init of the struct is also a valid empty world. */
void p3_phys_clear(P3PhysWorld *w);

/* Spawn a circle body; returns NULL if the pool is full. Positions/velocities
 * are px / px-per-second in FP=256, matching the runner's conventions. */
P3PhysBody *p3_phys_spawn(P3PhysWorld *w, p3_fixed x, p3_fixed y,
                          p3_fixed vx, p3_fixed vy, p3_fixed radius,
                          p3_fixed bounce, p3_fixed friction);

/* Advance one 1/60s tick: integrate under `gravity` (px/s^2, FP), collide
 * against the course's solid tiles, resolve contacts. Bodies that leave the
 * world downward are killed. `course` may be NULL (no static world). */
void p3_phys_step(P3PhysWorld *w, const P3RunCourse *course, p3_fixed gravity);

/* FNV-1a over live body state; for determinism tests only. */
uint32_t p3_phys_hash(const P3PhysWorld *w);

#endif
