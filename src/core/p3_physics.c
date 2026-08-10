/*
 * p3_physics — 2D fixed-point port of a subset of picophysics (Kazade, CC0).
 * See p3_physics.h and docs/PHYSICS_CREDITS.md for attribution and scope.
 */

#include "p3_physics.h"

/* Contact solve passes per tick. Upstream picophysics takes an iteration
 * count per step; two passes settle a chip resting in a tile corner. */
#define P3_PHYS_ITERATIONS 2

/* Below this approach speed (px/s) restitution is suppressed so settled
 * chips stop micro-bouncing — upstream's bounce_threshold (0.1 u/s scaled
 * to our px world). */
#define P3_PHYS_BOUNCE_CUTOFF (30 * P3_FP_ONE)

/* Penetration allowance and correction strength for the positional pass,
 * mirroring upstream's slop/percent scheme. */
#define P3_PHYS_SLOP (P3_FP_ONE / 8)              /* 1/8 px */
#define P3_PHYS_CORRECT_NUM 4                     /* correct 4/5 = 80% */
#define P3_PHYS_CORRECT_DEN 5

/* Bodies falling this far below the course are dead. */
#define P3_PHYS_KILL_MARGIN_PX 64

/* Integer sqrt of a 64-bit value; result fits 32 bits for all inputs we
 * produce (squared px distances in FP=256). Deterministic on both targets. */
static uint32_t p3_isqrt64(uint64_t v)
{
    uint64_t rem = 0u;
    uint64_t root = 0u;
    for (int i = 0; i < 32; ++i) {
        root <<= 1;
        rem = (rem << 2) | (v >> 62);
        v <<= 2;
        if (root < rem) {
            rem -= root + 1u;
            root += 2u;
        }
    }
    return (uint32_t)(root >> 1);
}

void p3_phys_clear(P3PhysWorld *w)
{
    for (int i = 0; i < P3_PHYS_MAX_BODIES; ++i) {
        w->bodies[i].alive = 0u;
    }
}

P3PhysBody *p3_phys_spawn(P3PhysWorld *w, p3_fixed x, p3_fixed y,
                          p3_fixed vx, p3_fixed vy, p3_fixed radius,
                          p3_fixed bounce, p3_fixed friction)
{
    for (int i = 0; i < P3_PHYS_MAX_BODIES; ++i) {
        P3PhysBody *b = &w->bodies[i];
        if (b->alive) {
            continue;
        }
        b->x = x;
        b->y = y;
        b->vx = vx;
        b->vy = vy;
        b->spin = 0;
        b->radius = radius;
        b->inv_mass = P3_FP_ONE;
        /* Solid disc: I = m*r^2/2, so 1/I = 2*inv_mass/r^2. */
        b->inv_inertia = p3_fixed_div(2 * b->inv_mass,
                                      p3_fixed_mul(radius, radius));
        b->bounce = bounce;
        b->friction = friction;
        b->damping = P3_FP_ONE / 4; /* gentle air drag; tuned for chips */
        b->alive = 1u;
        return b;
    }
    return (P3PhysBody *)0;
}

/* One contact between a body and a solid tile. `separation` is the gap along
 * the normal: negative when penetrating, positive for a predicted
 * (speculative) contact that hasn't touched yet. */
typedef struct P3PhysContact {
    p3_fixed nx;
    p3_fixed ny;
    p3_fixed separation;
    uint8_t valid;
} P3PhysContact;

/* Circle vs one solid tile (16px AABB): closest-point contact. */
static P3PhysContact contact_vs_tile(const P3PhysBody *b, int32_t tx, int32_t ty,
                                     p3_fixed reach)
{
    P3PhysContact c = {0, 0, 0, 0u};
    p3_fixed minx = p3_fixed_from_int(tx * P3_RUN_TILE);
    p3_fixed miny = p3_fixed_from_int(ty * P3_RUN_TILE);
    p3_fixed maxx = minx + p3_fixed_from_int(P3_RUN_TILE);
    p3_fixed maxy = miny + p3_fixed_from_int(P3_RUN_TILE);

    p3_fixed cx = b->x < minx ? minx : (b->x > maxx ? maxx : b->x);
    p3_fixed cy = b->y < miny ? miny : (b->y > maxy ? maxy : b->y);

    p3_fixed dx = b->x - cx;
    p3_fixed dy = b->y - cy;

    if (dx == 0 && dy == 0) {
        /* Centre inside the tile: push straight up (roof tiles are hit from
         * above in practice; a fixed normal keeps this deterministic). */
        c.nx = 0;
        c.ny = -P3_FP_ONE;
        c.separation = -b->radius;
        c.valid = 1u;
        return c;
    }

    uint64_t d2 = (uint64_t)((int64_t)dx * dx + (int64_t)dy * dy);
    p3_fixed dist = (p3_fixed)p3_isqrt64(d2);
    if (dist >= reach || dist == 0) {
        return c;
    }
    c.nx = p3_fixed_div(dx, dist);
    c.ny = p3_fixed_div(dy, dist);
    c.separation = dist - b->radius;
    c.valid = 1u;
    return c;
}

/* Impulse response for one body/tile contact. Port of picophysics
 * pp_solve_velocities specialised for a dynamic circle against static
 * geometry: the contact arm is parallel to the normal, so the normal impulse
 * has no angular term and only friction induces spin. */
static void solve_contact(P3PhysBody *b, const P3PhysContact *c)
{
    p3_fixed vn = p3_fixed_mul(b->vx, c->nx) + p3_fixed_mul(b->vy, c->ny);

    /* Speculative bias: a not-yet-touching contact may approach fast enough
     * to close the gap in exactly one tick (separation / dt = sep * 60). */
    p3_fixed allowed = c->separation > 0 ? c->separation * P3_TICKS_PER_SEC : 0;

    p3_fixed r = b->bounce;
    if (vn > -P3_PHYS_BOUNCE_CUTOFF && vn < P3_PHYS_BOUNCE_CUTOFF) {
        r = 0; /* too slow to bounce */
    }
    if (c->separation > 0) {
        r = 0; /* restitution only on real contact, never across a gap */
    }

    p3_fixed numerator = -p3_fixed_mul(P3_FP_ONE + r, vn) - allowed;
    p3_fixed j = p3_fixed_div(numerator, b->inv_mass);
    if (j <= 0) {
        return; /* separating or within the allowed approach speed */
    }

    b->vx += p3_fixed_mul(p3_fixed_mul(j, c->nx), b->inv_mass);
    b->vy += p3_fixed_mul(p3_fixed_mul(j, c->ny), b->inv_mass);

    /* Coulomb friction along the tangent, clamped to u*J. */
    p3_fixed tx = -c->ny;
    p3_fixed ty = c->nx;
    p3_fixed arm = p3_fixed_mul(b->radius, b->radius);
    /* Surface velocity at the contact includes rotation: v_t + spin*(-r). */
    p3_fixed vt = p3_fixed_mul(b->vx, tx) + p3_fixed_mul(b->vy, ty)
                  - p3_fixed_mul(b->spin, b->radius);
    p3_fixed fr_mass = b->inv_mass + p3_fixed_mul(arm, b->inv_inertia);
    if (fr_mass == 0) {
        return;
    }
    p3_fixed jt = p3_fixed_div(-vt, fr_mass);
    p3_fixed max_f = p3_fixed_mul(b->friction, j);
    if (jt > max_f) {
        jt = max_f;
    }
    if (jt < -max_f) {
        jt = -max_f;
    }
    b->vx += p3_fixed_mul(p3_fixed_mul(jt, tx), b->inv_mass);
    b->vy += p3_fixed_mul(p3_fixed_mul(jt, ty), b->inv_mass);
    /* cross(r_a, jt*t) = -jt*radius for a circle; spin follows the surface. */
    b->spin -= p3_fixed_mul(b->inv_inertia, p3_fixed_mul(jt, b->radius));
}

/* Direct positional projection out of penetration (pp_solve_positions). */
static void solve_position(P3PhysBody *b, const P3PhysContact *c)
{
    if (c->separation >= -P3_PHYS_SLOP) {
        return;
    }
    p3_fixed depth = -c->separation - P3_PHYS_SLOP;
    p3_fixed corr = (depth * P3_PHYS_CORRECT_NUM) / P3_PHYS_CORRECT_DEN;
    b->x += p3_fixed_mul(c->nx, corr);
    b->y += p3_fixed_mul(c->ny, corr);
}

/* Visit the solid tiles a body (inflated by `reach`) can touch. */
static void collide_body(P3PhysBody *b, const P3RunCourse *course,
                         int positional_pass)
{
    /* Reach covers the radius plus one tick of travel (speculative margin). */
    p3_fixed sx = b->vx < 0 ? -b->vx : b->vx;
    p3_fixed sy = b->vy < 0 ? -b->vy : b->vy;
    p3_fixed speed = sx > sy ? sx : sy;
    p3_fixed reach = b->radius + speed / P3_TICKS_PER_SEC;

    int32_t tx0 = p3_fixed_floor(b->x - reach) / P3_RUN_TILE;
    int32_t tx1 = p3_fixed_floor(b->x + reach) / P3_RUN_TILE;
    int32_t ty0 = p3_fixed_floor(b->y - reach) / P3_RUN_TILE;
    int32_t ty1 = p3_fixed_floor(b->y + reach) / P3_RUN_TILE;

    for (int32_t ty = ty0; ty <= ty1; ++ty) {
        for (int32_t tx = tx0; tx <= tx1; ++tx) {
            if (!p3_runner_is_solid(course, tx, ty)) {
                continue;
            }
            P3PhysContact c = contact_vs_tile(b, tx, ty, reach);
            if (!c.valid) {
                continue;
            }
            if (positional_pass) {
                solve_position(b, &c);
            } else {
                solve_contact(b, &c);
            }
        }
    }
}

void p3_phys_step(P3PhysWorld *w, const P3RunCourse *course, p3_fixed gravity)
{
    for (int i = 0; i < P3_PHYS_MAX_BODIES; ++i) {
        P3PhysBody *b = &w->bodies[i];
        if (!b->alive) {
            continue;
        }

        /* Integrate forces (pp_integrate_forces): gravity, then damping as
         * the linear approximation of exp(-x): v *= 1 - damping*dt. */
        b->vy += gravity / P3_TICKS_PER_SEC;
        p3_fixed damp = P3_FP_ONE - b->damping / P3_TICKS_PER_SEC;
        b->vx = p3_fixed_mul(b->vx, damp);
        b->vy = p3_fixed_mul(b->vy, damp);
        b->spin = p3_fixed_mul(b->spin, damp);

        if (course) {
            for (int pass = 0; pass < P3_PHYS_ITERATIONS; ++pass) {
                collide_body(b, course, 0);
            }
        }

        /* Integrate velocities (pp_integrate_velocities). */
        b->x += b->vx / P3_TICKS_PER_SEC;
        b->y += b->vy / P3_TICKS_PER_SEC;

        if (course) {
            collide_body(b, course, 1);

            p3_fixed kill_y = p3_fixed_from_int(
                (int32_t)course->rows * P3_RUN_TILE + P3_PHYS_KILL_MARGIN_PX);
            if (b->y > kill_y) {
                b->alive = 0u;
            }
        }
    }
}

uint32_t p3_phys_hash(const P3PhysWorld *w)
{
    uint32_t h = 2166136261u;
    for (int i = 0; i < P3_PHYS_MAX_BODIES; ++i) {
        const P3PhysBody *b = &w->bodies[i];
        if (!b->alive) {
            continue;
        }
        const uint32_t vals[5] = {
            (uint32_t)b->x, (uint32_t)b->y,
            (uint32_t)b->vx, (uint32_t)b->vy,
            (uint32_t)b->spin,
        };
        for (int v = 0; v < 5; ++v) {
            for (int byte = 0; byte < 4; ++byte) {
                h ^= (vals[v] >> (byte * 8)) & 0xffu;
                h *= 16777619u;
            }
        }
    }
    return h;
}
