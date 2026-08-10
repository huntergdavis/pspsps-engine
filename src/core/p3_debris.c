/*
 * Cosmetic debris chips for the zoomies runner. Physics by p3_physics, the
 * fixed-point picophysics port (docs/PHYSICS_CREDITS.md).
 */

#include "p3_debris.h"

#include "p3_runner_render.h"

/* Chips fall a touch lighter than the player's FEEL_GRAVITY_FALL (2050) so
 * grit hangs in the air just long enough to read. */
#define DEBRIS_GRAVITY p3_fixed_from_int(1400)

#define DEBRIS_RADIUS (P3_FP_ONE)          /* 1 px */
#define DEBRIS_BOUNCE ((p3_fixed)90)       /* ~0.35 */
#define DEBRIS_FRICTION ((p3_fixed)128)    /* ~0.5 */

/* Muted greys (BGR555, equal channels) that survive every fidelity tier. */
static const uint16_t DEBRIS_COLORS[3] = {0x2108u, 0x318Cu, 0x4A52u};

static uint32_t rng_next(P3Debris *d)
{
    uint32_t x = d->rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    d->rng = x;
    return x;
}

/* Uniform-ish integer in [lo, hi] (small ranges only; modulo bias is fine
 * for confetti). */
static int32_t rng_range(P3Debris *d, int32_t lo, int32_t hi)
{
    return lo + (int32_t)(rng_next(d) % (uint32_t)(hi - lo + 1));
}

void p3_debris_reset(P3Debris *d, uint64_t seed)
{
    p3_phys_clear(&d->world);
    /* Never let xorshift start at 0; fold both seed halves. */
    d->rng = (uint32_t)(seed ^ (seed >> 32)) | 1u;
    for (int i = 0; i < P3_PHYS_MAX_BODIES; ++i) {
        d->life[i] = 0;
        d->angle[i] = 0;
    }
}

static void spawn_burst(P3Debris *d, p3_fixed cx, p3_fixed cy, int count,
                        int32_t vx_lo, int32_t vx_hi,
                        int32_t vy_lo, int32_t vy_hi)
{
    for (int n = 0; n < count; ++n) {
        p3_fixed vx = p3_fixed_from_int(rng_range(d, vx_lo, vx_hi));
        p3_fixed vy = p3_fixed_from_int(rng_range(d, vy_lo, vy_hi));
        /* Scatter the origin a pixel or two so bursts read as a puff. */
        p3_fixed ox = (p3_fixed)rng_range(d, -2 * P3_FP_ONE, 2 * P3_FP_ONE);
        p3_fixed oy = (p3_fixed)rng_range(d, -P3_FP_ONE, P3_FP_ONE);
        P3PhysBody *b = p3_phys_spawn(&d->world, cx + ox, cy + oy, vx, vy,
                                      DEBRIS_RADIUS, DEBRIS_BOUNCE,
                                      DEBRIS_FRICTION);
        if (!b) {
            return; /* pool full; drop the rest of the burst */
        }
        int idx = (int)(b - d->world.bodies);
        d->life[idx] = (int16_t)rng_range(d, 70, 110);
        d->angle[idx] = 0;
    }
}

void p3_debris_step(P3Debris *d, const P3Runner *r)
{
    /* Player sprite is 16px; bursts originate at the feet / centre. */
    p3_fixed feet_x = r->player.x + p3_fixed_from_int(8);
    p3_fixed feet_y = r->player.y + p3_fixed_from_int(15);
    p3_fixed mid_y = r->player.y + p3_fixed_from_int(8);

    if (r->event_landed) {
        spawn_burst(d, feet_x, feet_y, 3, -70, 30, -90, -30);
    }
    if (r->event_double) {
        spawn_burst(d, feet_x, feet_y, 4, -40, 40, 20, 80);
    }
    if (r->event_hit) {
        spawn_burst(d, feet_x, mid_y, 6, -90, 90, -130, -40);
    }

    p3_phys_step(&d->world, &r->course, DEBRIS_GRAVITY);

    for (int i = 0; i < P3_PHYS_MAX_BODIES; ++i) {
        P3PhysBody *b = &d->world.bodies[i];
        if (!b->alive) {
            continue;
        }
        if (d->life[i] > 0) {
            d->life[i]--;
        }
        if (d->life[i] == 0) {
            b->alive = 0u;
            continue;
        }
        d->angle[i] += b->spin / P3_TICKS_PER_SEC;
    }
}

void p3_debris_render(const P3Debris *d, const P3Runner *r, P3RenderList *out)
{
    int32_t cam = p3_runner_render_camera(r);
    int32_t y_off = p3_runner_render_world_y_offset(r);

    for (int i = 0; i < P3_PHYS_MAX_BODIES; ++i) {
        const P3PhysBody *b = &d->world.bodies[i];
        if (!b->alive) {
            continue;
        }
        int32_t sx = p3_fixed_floor(b->x) - cam;
        int32_t sy = p3_fixed_floor(b->y) + y_off;
        if (sx < -4 || sx > 324 || sy < -4 || sy > 244) {
            continue;
        }
        uint16_t color = DEBRIS_COLORS[(uint32_t)i % 3u];
        /* Tumble read: the integrated angle picks a squash axis, so spinning
         * chips flicker 2x2 / 3x1 / 1x3 as they roll. */
        int32_t phase = (p3_fixed_floor(d->angle[i] * 4)) & 3;
        int16_t wpx = 2, hpx = 2;
        if (b->spin > P3_FP_ONE / 2 || b->spin < -P3_FP_ONE / 2) {
            if (phase == 1) {
                wpx = 3;
                hpx = 1;
            } else if (phase == 3) {
                wpx = 1;
                hpx = 3;
            }
        }
        p3_render_push_rect(out, (int16_t)(sx - wpx / 2), (int16_t)(sy - hpx / 2),
                            wpx, hpx, color);
    }
}
