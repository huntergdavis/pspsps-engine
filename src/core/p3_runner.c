#include "p3_runner.h"

#include <string.h>

/* ------------------------------------------------------------------ *
 * Physics feel (live "runtime_feel" from zoomies), in fixed-point.
 * The bouncy feel is dual gravity: a floaty rise while the jump is held and
 * still ascending, a snappy fall otherwise. Variable jump height comes purely
 * from that gate — releasing jump does not cut velocity, it just flips the
 * `jumping` flag so gravity_fall takes over.
 * ------------------------------------------------------------------ */
/* Jump feel, tuned for a crisper launch and snappier fall than the terminal
 * original (which felt slightly floaty/laggy in the emulator). Retune here — the
 * bespoke level 1's flat intro is the test bed. */
#define FEEL_JUMP_SPEED    p3_fixed_from_int(430)   /* px/s — crisp launch pop */
#define FEEL_GRAVITY_RISE  p3_fixed_from_int(820)   /* px/s^2 — still floaty up */
#define FEEL_GRAVITY_FALL  p3_fixed_from_int(2050)  /* snappier descent */
#define FEEL_MAX_FALL      p3_fixed_from_int(820)
#define FEEL_RUN_ACCEL     340                       /* px/s^2 (int, base) */
#define FEEL_AIR_ACCEL     p3_fixed_from_int(420)
#define FEEL_DOWN_FASTFALL p3_fixed_from_int(1400)
/* Coyote/buffer windows. scamper holds a fractional 0.09s / 0.10s and
 * decrements-then-checks, giving an effective 5-tick coyote window and 6-tick
 * buffer window. We decrement-then-check too, so we seed one higher than the
 * naive round to reproduce the same usable window (0.09*60 = 5.4 -> 6 usable
 * after the pre-check decrement; 0.10*60 = 6.0 -> 6). */
#define FEEL_COYOTE_TICKS  6u
#define FEEL_BUFFER_TICKS  4u   /* shorter queue -> jump feels less laggy */
#define FEEL_MAX_AIR_JUMPS 1u

/* Course-planning feel ("base_feel" default) — deliberately more conservative
 * than the live feel, so generated gaps stay clearable. */
#define PLAN_JUMP_SPEED    p3_fixed_from_int(360)
#define PLAN_GRAVITY_RISE  p3_fixed_from_int(900)
#define PLAN_GRAVITY_FALL  p3_fixed_from_int(2200)

#define CAMERA_LEFT_MARGIN 96   /* px (~0.30 of a 320px view) */
#define PRACTICE_BASE_RUN_SPEED p3_fixed_from_int(160)
#define RUN_PACE_NUMERATOR 7
#define RUN_PACE_DENOMINATOR 10

/* ------------------------------------------------------------------ *
 * Difficulty tuning.
 * ------------------------------------------------------------------ */
typedef struct P3RunTuning {
    int32_t start_speed;
    int32_t max_speed;
    int32_t ramp_px;
    int32_t bw_min;
    int32_t bw_max;
    int32_t gap_pct;
    int32_t gap_max;
    int32_t climb_max;
    int32_t haz_pct;
    int32_t treat_pct;
    int32_t bird_pct;
} P3RunTuning;

static const P3RunTuning TUNING[P3_RUN_DIFFICULTY_COUNT] = {
    /* Cruise   */ {150, 230, 8000, 10, 18, 45, 2, 1,  8, 25,  2},
    /* Standard */ {180, 300, 7000,  8, 15, 65, 3, 2, 15, 25,  5},
    /* Frantic  */ {215, 390, 6000,  7, 12, 85, 4, 2, 25, 20, 10},
};

static const P3RunTuning *tuning_for(P3RunDifficulty d)
{
    if ((unsigned)d >= P3_RUN_DIFFICULTY_COUNT) {
        d = P3_RUN_STANDARD;
    }
    return &TUNING[d];
}

/* ------------------------------------------------------------------ *
 * Deterministic 64-bit xorshift RNG (matches the zoomies generator).
 * ------------------------------------------------------------------ */
typedef struct P3Rng {
    uint64_t state;
} P3Rng;

static void rng_init(P3Rng *rng, uint64_t seed)
{
    rng->state = seed | 1u; /* avoid the all-zero state */
}

static uint64_t rng_next(P3Rng *rng)
{
    uint64_t x = rng->state;
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    rng->state = x;
    return x;
}

/* Inclusive integer in [lo, hi]. */
static int32_t rng_range(P3Rng *rng, int32_t lo, int32_t hi)
{
    if (hi <= lo) {
        return lo;
    }
    return lo + (int32_t)(rng_next(rng) % (uint64_t)(hi - lo + 1));
}

/* ------------------------------------------------------------------ *
 * Speed ramp + jump-envelope bounds.
 * ------------------------------------------------------------------ */
p3_fixed p3_runner_run_speed(P3RunDifficulty difficulty, int32_t x_px)
{
    const P3RunTuning *t = tuning_for(difficulty);
    p3_fixed base_speed;
    p3_fixed f;

    if (x_px <= 0) {
        f = 0;
    } else if (x_px >= t->ramp_px) {
        f = P3_FP_ONE;
    } else {
        f = (p3_fixed)(((int64_t)x_px << P3_FP_SHIFT) / t->ramp_px);
    }
    base_speed = p3_fixed_from_int(t->start_speed) +
        p3_fixed_mul(p3_fixed_from_int(t->max_speed - t->start_speed), f);
    return (p3_fixed)(((int64_t)base_speed * RUN_PACE_NUMERATOR) /
                      RUN_PACE_DENOMINATOR);
}

/* Auto-run speed actually used: a fixed gentle pace in the practice area (so the
 * spaced power-downs each register between i-frame windows at any difficulty),
 * otherwise the difficulty's ramping speed. */
static p3_fixed effective_run_speed(const P3Runner *r, int32_t x_px)
{
    if (r->practice) {
        return (p3_fixed)(((int64_t)PRACTICE_BASE_RUN_SPEED *
                           RUN_PACE_NUMERATOR) / RUN_PACE_DENOMINATOR);
    }
    return p3_runner_run_speed(r->difficulty, x_px);
}

/* Integer sqrt of a non-negative fixed value, returning a fixed result r with
 * (r/FP)^2 ~= (a/FP): r = isqrt(a << FP_SHIFT). */
static p3_fixed fixed_sqrt(p3_fixed a)
{
    uint64_t n;
    uint64_t x;
    uint64_t bit;

    if (a <= 0) {
        return 0;
    }
    n = ((uint64_t)a) << P3_FP_SHIFT;
    x = 0;
    bit = (uint64_t)1 << 62;
    while (bit > n) {
        bit >>= 2;
    }
    while (bit != 0) {
        if (n >= x + bit) {
            n -= x + bit;
            x = (x >> 1) + bit;
        } else {
            x >>= 1;
        }
        bit >>= 2;
    }
    return (p3_fixed)x;
}

/* Full-hold single-jump envelope at run speed v: horizontal reach and peak
 * height, from the conservative planning feel. Closed form of the scamper
 * fairness sim: ascend under gravity_rise, descend to takeoff height under
 * gravity_fall. */
static void jump_envelope(p3_fixed v, int32_t *out_reach_px, int32_t *out_peak_px)
{
    p3_fixed vj = PLAN_JUMP_SPEED;
    p3_fixed peak = p3_fixed_div(p3_fixed_mul(vj, vj), 2 * PLAN_GRAVITY_RISE);
    p3_fixed t_up = p3_fixed_div(vj, PLAN_GRAVITY_RISE);
    p3_fixed t_down = fixed_sqrt(p3_fixed_div(2 * peak, PLAN_GRAVITY_FALL));
    p3_fixed reach = p3_fixed_mul(v, t_up + t_down);

    *out_peak_px = p3_fixed_floor(peak);
    *out_reach_px = p3_fixed_floor(reach);
    if (*out_peak_px < 0) {
        *out_peak_px = 0;
    }
    if (*out_reach_px < 0) {
        *out_reach_px = 0;
    }
}

/* Conservative tile budgets: SAFETY = 0.8 (= *8/10). */
static void bounds_tiles(p3_fixed v, int32_t *out_max_gap, int32_t *out_max_climb)
{
    int32_t reach_px;
    int32_t peak_px;

    jump_envelope(v, &reach_px, &peak_px);
    *out_max_gap = (reach_px * 8 / 10) / P3_RUN_TILE;
    *out_max_climb = (peak_px * 8 / 10) / P3_RUN_TILE;
    if (*out_max_gap < 1) {
        *out_max_gap = 1;
    }
    if (*out_max_climb < 1) {
        *out_max_climb = 1;
    }
}

/* ------------------------------------------------------------------ *
 * Course generation.
 * ------------------------------------------------------------------ */
int p3_runner_is_solid(const P3RunCourse *course, int32_t tx, int32_t ty)
{
    if (tx < 0 || ty < 0 || tx >= (int32_t)course->width_tiles || ty >= (int32_t)course->rows) {
        return 0;
    }
    return ty >= (int32_t)course->roof[tx];
}

static void fill_building(P3RunCourse *course, int32_t x0, int32_t width, int32_t roof)
{
    int32_t tx;

    for (tx = x0; tx < x0 + width && tx < (int32_t)course->width_tiles; tx++) {
        if (tx >= 0) {
            course->roof[tx] = (uint8_t)roof;
        }
    }
}

static int32_t clamp_i32(int32_t v, int32_t lo, int32_t hi)
{
    if (v < lo) {
        return lo;
    }
    if (v > hi) {
        return hi;
    }
    return v;
}

static void generate_course(P3RunCourse *course, uint64_t seed, P3RunDifficulty difficulty)
{
    const P3RunTuning *t = tuning_for(difficulty);
    P3Rng rng;
    int32_t rows = P3_RUN_ROWS;
    int32_t roof_min = (rows * 28) / 100;
    int32_t roof_max = (rows * 62) / 100;
    int32_t max_down = 4;
    int32_t cur_roof;
    int32_t first_w;
    int32_t x;
    int32_t i;

    memset(course, 0, sizeof(*course));
    course->width_tiles = P3_RUN_COURSE_TILES;
    course->rows = (uint16_t)rows;
    for (i = 0; i < P3_RUN_COURSE_TILES; i++) {
        course->roof[i] = (uint8_t)rows; /* default: open gap */
    }

    rng_init(&rng, seed);

    cur_roof = (roof_min + roof_max) / 2;
    first_w = t->bw_max > 6 ? t->bw_max : 6;
    fill_building(course, 0, first_w, cur_roof);
    x = first_w;
    course->spawn_x = p3_fixed_from_int(2 * P3_RUN_TILE);
    course->spawn_y = p3_fixed_from_int(cur_roof * P3_RUN_TILE - P3_RUN_TILE);

    while (x < (int32_t)course->width_tiles) {
        p3_fixed v = p3_runner_run_speed(difficulty, x * P3_RUN_TILE);
        int32_t max_gap;
        int32_t max_climb;
        int32_t up_room;
        int32_t down_room;
        int32_t next_roof;
        int32_t up;
        int32_t gap_cap;
        int32_t gap_w;
        int32_t bw;
        int32_t make_gap;

        bounds_tiles(v, &max_gap, &max_climb);
        make_gap = rng_range(&rng, 0, 99) < t->gap_pct;
        if (make_gap) {
            up_room = max_climb;
            if (up_room > t->climb_max) {
                up_room = t->climb_max;
            }
            if ((max_gap - 1) / 2 < up_room) {
                up_room = (max_gap - 1) / 2;
            }
            if (cur_roof - roof_min < up_room) {
                up_room = cur_roof - roof_min;
            }
            if (up_room < 0) {
                up_room = 0;
            }
            down_room = roof_max - cur_roof;
            if (down_room > max_down) {
                down_room = max_down;
            }
            if (down_room < 0) {
                down_room = 0;
            }
            next_roof = cur_roof + rng_range(&rng, -up_room, down_room);

            up = cur_roof - next_roof;
            if (up < 0) {
                up = 0;
            }
            gap_cap = max_gap - 2 * up;
            if (gap_cap > t->gap_max) {
                gap_cap = t->gap_max;
            }
            if (gap_cap < 1) {
                gap_cap = 1;
            }
            gap_w = rng_range(&rng, 1, gap_cap);
        } else {
            /* Quiet stretches are genuinely continuous: changing height here
             * would create an unavoidable wall with no jump runway. */
            next_roof = cur_roof;
            gap_w = 0;
        }
        /* gap columns stay open (roof == rows) */
        x += gap_w;
        if (x >= (int32_t)course->width_tiles) {
            break;
        }

        bw = rng_range(&rng, t->bw_min, t->bw_max);
        bw = clamp_i32(bw, 1, (int32_t)course->width_tiles - x);
        fill_building(course, x, bw, next_roof);

        /* One encounter roll makes the table percentages literal. Ineligible
         * encounters resolve to empty space instead of silently increasing a
         * different type's density. Hazards keep four safe landing tiles and
         * three clear departure tiles; birds need enough roof for their strafe. */
        {
            int32_t encounter = rng_range(&rng, 0, 99);
            if (encounter < t->haz_pct) {
                if (bw >= 8) {
                    int32_t col = x + rng_range(&rng, 4, bw - 4);
                    if (course->obstacle_count < P3_RUN_MAX_OBSTACLES) {
                        P3RunObstacle *o = &course->obstacles[course->obstacle_count++];
                        o->x = p3_fixed_from_int(col * P3_RUN_TILE + 2);
                        o->y = p3_fixed_from_int(next_roof * P3_RUN_TILE - 14);
                        o->w = 12;
                        o->h = 14;
                    }
                }
            } else if (encounter < t->haz_pct + t->treat_pct) {
                if (bw >= 6) {
                    int32_t col = x + rng_range(&rng, 3, bw - 3);
                    if (course->treat_count < P3_RUN_MAX_TREATS) {
                        P3RunTreat *tr = &course->treats[course->treat_count++];
                        tr->x = p3_fixed_from_int(col * P3_RUN_TILE + 2);
                        tr->y = p3_fixed_from_int(next_roof * P3_RUN_TILE - 14);
                        tr->w = 12;
                        tr->h = 14;
                        tr->taken = 0;
                    }
                }
            } else if (encounter < t->haz_pct + t->treat_pct + t->bird_pct) {
                if (bw >= 10) {
                    int32_t center = (x * P3_RUN_TILE) + (bw * P3_RUN_TILE) / 2;
                    int32_t dive = rng_range(&rng, 0, 1);
                    if (course->bird_count < P3_RUN_MAX_BIRDS) {
                        P3RunBird *b = &course->birds[course->bird_count++];
                        b->home_x = p3_fixed_from_int(center);
                        b->dive = (uint8_t)dive;
                        b->w = 14;
                        b->h = 12;
                        if (dive) {
                            b->home_y = p3_fixed_from_int(next_roof * P3_RUN_TILE - 34);
                        } else {
                            b->home_y = p3_fixed_from_int(next_roof * P3_RUN_TILE - 12);
                        }
                        b->x = b->home_x;
                        b->y = b->home_y;
                    }
                }
            }
        }

        x += bw;
        cur_roof = next_roof;
    }

    /* Guarantee a solid finish so P3_RUN_MAXED is actually reachable: without
     * this the loop can break right after a gap, leaving the course ending in a
     * bottomless gap the player falls into (FELL) before crossing the finish
     * line. Fill a landing platform on the trailing columns.
     *
     * Critically, the platform roof matches the NEAREST solid column to its left
     * (not the last building's roof). That makes the finish flat with the ground
     * that leads into it: it can never present a taller wall flush against
     * walkable ground, which would trap a grounded auto-runner (can't fall, can't
     * pass) in an endless RUNNING state. When a generated gap precedes the
     * platform, that gap is preserved (bounded by the fairness ceiling, so it's
     * clearable) and a non-jumping player simply falls (FELL) rather than ramming.
     * Runs after the RNG loop, so it draws no RNG and cannot desync a seed. */
    {
        int32_t finish_w = 8;
        int32_t start = (int32_t)course->width_tiles - finish_w;
        int32_t approach_roof = cur_roof;
        int32_t c;

        if (start < 1) {
            start = 1; /* never disturb the spawn building at column 0 */
        }
        for (c = start - 1; c >= 0; c--) {
            if (course->roof[c] < (int32_t)course->rows) {
                approach_roof = course->roof[c];
                break;
            }
        }
        approach_roof = clamp_i32(approach_roof, roof_min, roof_max);
        fill_building(course, start, (int32_t)course->width_tiles - start, approach_roof);
    }
}

/* ------------------------------------------------------------------ *
 * Collision helpers.
 * ------------------------------------------------------------------ */
static int solid_in_rect(const P3RunCourse *course, p3_fixed x, p3_fixed y, int32_t w_px, int32_t h_px)
{
    /* Exclusive far edge (subtract one sub-unit before flooring), matching the
     * scamper AABB epsilon so tile-aligned boxes don't over-report. */
    int32_t tx0 = p3_fixed_floor(x) / P3_RUN_TILE;
    int32_t tx1 = p3_fixed_floor(x + p3_fixed_from_int(w_px) - 1) / P3_RUN_TILE;
    int32_t ty0 = p3_fixed_floor(y) / P3_RUN_TILE;
    int32_t ty1 = p3_fixed_floor(y + p3_fixed_from_int(h_px) - 1) / P3_RUN_TILE;
    int32_t tx;
    int32_t ty;

    /* floor division for negatives: p3_fixed_floor already floors, but the
     * /P3_RUN_TILE truncates toward zero — guard the negative case. */
    if (p3_fixed_floor(x) < 0 && (p3_fixed_floor(x) % P3_RUN_TILE) != 0) {
        tx0 -= 1;
    }
    if (p3_fixed_floor(y) < 0 && (p3_fixed_floor(y) % P3_RUN_TILE) != 0) {
        ty0 -= 1;
    }

    for (ty = ty0; ty <= ty1; ty++) {
        for (tx = tx0; tx <= tx1; tx++) {
            if (p3_runner_is_solid(course, tx, ty)) {
                return 1;
            }
        }
    }
    return 0;
}

/* Move the player along ONE axis in <=1px sub-steps, stopping (and zeroing that
 * axis velocity) on a solid collision. Returns 1 if it blocked.
 *
 * Single-axis contract: exactly one of dx/dy must be non-zero. It subtracts the
 * step from the combined magnitude while advancing whichever axis is active, so
 * a diagonal (both non-zero) call would over-travel and mis-resolve. Both call
 * sites honor this (X then Y, separately); the rooftop world has no ceilings
 * above walkable space, so no corner/head-bump correction is needed. */
static int step_axis(P3Runner *r, p3_fixed dx, p3_fixed dy)
{
    p3_fixed remaining;
    p3_fixed sign_x = dx > 0 ? 1 : (dx < 0 ? -1 : 0);
    p3_fixed sign_y = dy > 0 ? 1 : (dy < 0 ? -1 : 0);
    p3_fixed total = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);

    if (total == 0) {
        return 0;
    }
    remaining = total;
    while (remaining > 0) {
        p3_fixed s = remaining < P3_FP_ONE ? remaining : P3_FP_ONE;
        p3_fixed nx = r->player.x + sign_x * (dx != 0 ? s : 0);
        p3_fixed ny = r->player.y + sign_y * (dy != 0 ? s : 0);

        if (solid_in_rect(&r->course, nx, ny, P3_RUN_PLAYER_W, P3_RUN_PLAYER_H)) {
            if (dx != 0) {
                r->player.vx = 0;
            }
            if (dy != 0) {
                r->player.vy = 0;
            }
            return 1;
        }
        r->player.x = nx;
        r->player.y = ny;
        remaining -= s;
    }
    return 0;
}

static int detect_grounded(const P3Runner *r)
{
    /* A 1px strip just below the feet, inset 2px each side. */
    return solid_in_rect(
        &r->course,
        r->player.x + p3_fixed_from_int(2),
        r->player.y + p3_fixed_from_int(P3_RUN_PLAYER_H),
        P3_RUN_PLAYER_W - 4,
        1);
}

/* ------------------------------------------------------------------ *
 * AABB overlap in px (for decorations / hazards).
 * ------------------------------------------------------------------ */
static int boxes_overlap(p3_fixed ax, p3_fixed ay, int32_t aw, int32_t ah,
                         p3_fixed bx, p3_fixed by, int32_t bw, int32_t bh)
{
    p3_fixed aw_f = p3_fixed_from_int(aw);
    p3_fixed ah_f = p3_fixed_from_int(ah);
    p3_fixed bw_f = p3_fixed_from_int(bw);
    p3_fixed bh_f = p3_fixed_from_int(bh);

    return ax < bx + bw_f && ax + aw_f > bx &&
           ay < by + bh_f && ay + ah_f > by;
}

/* ------------------------------------------------------------------ *
 * Fidelity / scoring.
 * ------------------------------------------------------------------ */
static p3_fixed pristine_mult(uint32_t pristine)
{
    /* 1.0 + min(pristine/600, 2.0), so 1x ramping to a 3x cap. */
    p3_fixed extra = (p3_fixed)(((int64_t)pristine << P3_FP_SHIFT) / 600);
    if (extra > 2 * P3_FP_ONE) {
        extra = 2 * P3_FP_ONE;
    }
    return P3_FP_ONE + extra;
}

/* ------------------------------------------------------------------ *
 * Public API.
 * ------------------------------------------------------------------ */
/* Spawn the player onto the (already-built) course and reset run state. */
static void reset_player_from_course(P3Runner *r)
{
    r->player.x = r->course.spawn_x;
    r->player.y = r->course.spawn_y;
    r->player.vx = effective_run_speed(r, p3_fixed_floor(r->player.x));
    r->player.vy = 0;
    r->player.air_jumps = FEEL_MAX_AIR_JUMPS;
    r->player.grounded = (uint8_t)detect_grounded(r);

    r->fidelity = P3_RUN_MAX_FIDELITY;
    r->outcome = P3_RUN_RUNNING;
    r->camera_x = p3_fixed_floor(r->player.x) - CAMERA_LEFT_MARGIN;
    if (r->camera_x < 0) {
        r->camera_x = 0;
    }
}

void p3_runner_init(P3Runner *r, uint64_t seed, P3RunDifficulty difficulty)
{
    memset(r, 0, sizeof(*r));
    r->seed = seed;
    r->difficulty = (unsigned)difficulty < P3_RUN_DIFFICULTY_COUNT ? difficulty : P3_RUN_STANDARD;
    generate_course(&r->course, seed, r->difficulty);
    reset_player_from_course(r);
}

/* Add a static hazard / treat on a flat roof at tile column `col`. */
static void add_hazard(P3RunCourse *course, int32_t col, int32_t roof)
{
    if (course->obstacle_count < P3_RUN_MAX_OBSTACLES) {
        P3RunObstacle *o = &course->obstacles[course->obstacle_count++];
        o->x = p3_fixed_from_int(col * P3_RUN_TILE + 2);
        o->y = p3_fixed_from_int(roof * P3_RUN_TILE - 14);
        o->w = 12;
        o->h = 14;
    }
}

static void add_treat(P3RunCourse *course, int32_t col, int32_t roof)
{
    if (course->treat_count < P3_RUN_MAX_TREATS) {
        P3RunTreat *t = &course->treats[course->treat_count++];
        t->x = p3_fixed_from_int(col * P3_RUN_TILE + 2);
        t->y = p3_fixed_from_int(roof * P3_RUN_TILE - 14);
        t->w = 12;
        t->h = 14;
        t->taken = 0;
    }
}

/* The practice course (see p3_runner_init_level1). Hand-authored, no RNG: a flat
 * training area carrying four power-downs and four power-ups. The fourth item
 * at each boundary previews the clamped tier's presentation effect without
 * changing fidelity, so all eight era-specific cards are reachable. */
#define PRACTICE_WIDTH 320
#define PRACTICE_ROOF 8
/* Wrap when the player nears the end, teleporting back to a matching flat point.
 * Both endpoints sit in empty runway with >1 screen of flat on each side, so the
 * jump is seamless. */
#define PRACTICE_WRAP_FROM_TILE 300
#define PRACTICE_WRAP_TO_TILE 24

static void build_practice_course(P3RunCourse *course)
{
    const int32_t roof = PRACTICE_ROOF;
    const int32_t hazards[4] = {48, 72, 96, 120};
    const int32_t treats[4] = {152, 176, 200, 224};
    int32_t i;
    int32_t c;

    memset(course, 0, sizeof(*course));
    course->width_tiles = (uint16_t)PRACTICE_WIDTH;
    course->rows = (uint16_t)P3_RUN_ROWS;
    for (c = 0; c < PRACTICE_WIDTH; c++) {
        course->roof[c] = (uint8_t)roof; /* flat throughout — no gaps, no falls */
    }
    for (i = 0; i < 4; i++) {
        add_hazard(course, hazards[i], roof);
    }
    for (i = 0; i < 4; i++) {
        add_treat(course, treats[i], roof);
    }

    course->spawn_x = p3_fixed_from_int(8 * P3_RUN_TILE);
    course->spawn_y = p3_fixed_from_int(roof * P3_RUN_TILE - P3_RUN_TILE);
}

void p3_runner_init_level1(P3Runner *r, P3RunDifficulty difficulty)
{
    memset(r, 0, sizeof(*r));
    r->seed = 0;
    r->difficulty = (unsigned)difficulty < P3_RUN_DIFFICULTY_COUNT ? difficulty : P3_RUN_STANDARD;
    build_practice_course(&r->course);
    r->practice = 1u;
    r->loop = 1u;
    r->loop_wrap_x_px = PRACTICE_WRAP_FROM_TILE * P3_RUN_TILE;
    r->loop_delta_px = (PRACTICE_WRAP_FROM_TILE - PRACTICE_WRAP_TO_TILE) * P3_RUN_TILE;
    reset_player_from_course(r);
}

static void step_birds(P3Runner *r)
{
    /* Track (strafe): x = home_x + 52*sin(age * 2pi/200). Swoop (dive):
     * y = home_y + 22*sin(age * 2pi/70). scamper increments the mob age at the
     * start of its step, so tick N evaluates at age N+1 — we match that phase.
     * The phase depends only on the frame, so both offsets are computed once
     * per tick (not per bird). age*256 is done in unsigned 64-bit so it cannot
     * overflow on an arbitrarily long run. */
    uint16_t i;
    uint64_t age = (uint64_t)r->frame + 1u;
    int32_t track_angle = (int32_t)((age * 256u) / 200u);
    int32_t dive_angle = (int32_t)((age * 256u) / 70u);
    p3_fixed track_off = (p3_fixed_from_int(52) * p3_fixed_sin(track_angle)) / P3_FP_ONE;
    p3_fixed dive_off = (p3_fixed_from_int(22) * p3_fixed_sin(dive_angle)) / P3_FP_ONE;

    for (i = 0; i < r->course.bird_count; i++) {
        P3RunBird *b = &r->course.birds[i];
        if (b->dive) {
            b->x = b->home_x;
            b->y = b->home_y + dive_off;
        } else {
            b->x = b->home_x + track_off;
            b->y = b->home_y;
        }
    }
}

static void apply_hit(P3Runner *r)
{
    if (r->practice && r->fidelity <= 1u) {
        /* Boundary showcase: keep level 1 active but still surface its OOPS
         * card exactly once. Grace prevents retriggering while overlapping. */
        r->invuln = P3_RUN_HIT_GRACE;
        r->pristine = 0;
        r->event_hit = 1;
        return;
    }

    r->invuln = P3_RUN_HIT_GRACE;
    r->pristine = 0;
    r->event_hit = 1;
    if (r->practice) {
        r->fidelity--;
        return;
    }
    if (r->fidelity > 0) {
        r->fidelity--;
    }
    if (r->fidelity == 0) {
        r->outcome = P3_RUN_DOWNED;
    }
}

void p3_runner_step(P3Runner *r, const P3RunInput *input)
{
    P3RunPlayer *p = &r->player;
    p3_fixed v;
    p3_fixed run_accel_fp;
    p3_fixed accel_fp;
    p3_fixed grav_fp;
    p3_fixed x0_fixed;
    int32_t max_run_px;
    int32_t px0;
    uint8_t was_grounded;
    uint8_t healed;
    uint16_t i;

    /* True no-op once the run has ended: return before touching ANY state,
     * including the event flags and did_double (which are in the state hash),
     * so a redundant post-end step() can't perturb the hash. */
    if (r->outcome != P3_RUN_RUNNING) {
        return;
    }

    r->event_hit = 0;
    r->event_heal = 0;
    r->event_jumped = 0;
    r->event_double = 0;
    r->event_landed = 0;
    p->did_double = 0;

    px0 = p3_fixed_floor(p->x);
    x0_fixed = p->x;
    was_grounded = p->grounded;

    /* Speed ramps with distance; feed it into the run target this tick. */
    v = effective_run_speed(r, px0);
    max_run_px = p3_fixed_floor(v);

    /* --- contacts from rest position --- */
    p->grounded = (uint8_t)detect_grounded(r);

    /* --- timers --- */
    if (p->grounded) {
        p->coyote = FEEL_COYOTE_TICKS;
        p->air_jumps = FEEL_MAX_AIR_JUMPS;
        p->jumping = 0;
    } else if (p->coyote > 0) {
        p->coyote--;
    }
    if (p->buffer > 0) {
        p->buffer--;
    }
    if (input->jump_pressed) {
        p->buffer = FEEL_BUFFER_TICKS;
    }

    /* --- jump resolution (buffered) --- */
    if (p->buffer > 0) {
        if (p->grounded || p->coyote > 0) {
            p->vy = -FEEL_JUMP_SPEED;
            p->buffer = 0;
            p->coyote = 0;
            p->grounded = 0;
            p->jumping = 1;
            p->air_jumps = FEEL_MAX_AIR_JUMPS;
            r->event_jumped = 1;
        } else if (p->air_jumps > 0) {
            p->vy = -FEEL_JUMP_SPEED;
            p->air_jumps--;
            p->did_double = 1;
            p->buffer = 0;
            p->jumping = 1;
            r->event_double = 1;
        }
    }

    /* --- jump-cut / hold gate: release (or apex) switches gravity to fall --- */
    if (!input->jump_held || p->vy >= 0) {
        p->jumping = 0;
    }

    /* --- horizontal accel toward run speed (auto-run right) --- */
    {
        int32_t ra = FEEL_RUN_ACCEL;
        if (2 * max_run_px > ra) {
            ra = 2 * max_run_px;
        }
        run_accel_fp = p3_fixed_from_int(ra);
        accel_fp = p->grounded ? run_accel_fp : FEEL_AIR_ACCEL;
        p->vx += p3_fixed_per_tick(accel_fp);
        if (p->vx > v) {
            p->vx = v;
        }
        if (p->vx < 0) {
            p->vx = 0;
        }
    }

    /* --- gravity (dual) --- */
    {
        int rising = p->vy < 0;
        grav_fp = (rising && input->jump_held && p->jumping) ? FEEL_GRAVITY_RISE : FEEL_GRAVITY_FALL;
        p->vy += p3_fixed_per_tick(grav_fp);
        if (input->down_held && !p->grounded) {
            p->vy += p3_fixed_per_tick(FEEL_DOWN_FASTFALL);
        }
        if (p->vy > FEEL_MAX_FALL) {
            p->vy = FEEL_MAX_FALL;
        }
    }

    /* --- integrate with collision, X then Y --- */
    step_axis(r, p3_fixed_per_tick(p->vx), 0);
    step_axis(r, 0, p3_fixed_per_tick(p->vy));

    /* --- recompute grounded for landing fx --- */
    p->grounded = (uint8_t)detect_grounded(r);
    if (p->grounded && !was_grounded) {
        r->event_landed = 1;
    }

    /* --- birds move on their own clock --- */
    step_birds(r);

    /* --- end conditions --- */
    if (p->y > p3_fixed_from_int((int32_t)r->course.rows * P3_RUN_TILE)) {
        r->outcome = P3_RUN_FELL;
    }
    if (r->outcome == P3_RUN_RUNNING &&
        p->x + p3_fixed_from_int(P3_RUN_PLAYER_W) >=
            p3_fixed_from_int((int32_t)r->course.width_tiles * P3_RUN_TILE)) {
        r->outcome = P3_RUN_MAXED;
    }
    /* The run-ending tick stops here: like scamper's `Tick::Ended` breaking out
     * before the score/heal/hazard update, the fatal (or finishing) tick neither
     * scores nor heals nor advances the frame counter. */
    if (r->outcome != P3_RUN_RUNNING) {
        return;
    }

    /* --- i-frames --- */
    if (r->invuln > 0) {
        r->invuln--;
    }

    /* --- treats heal, then (only if no heal) hazards hurt --- */
    /* scamper's advance() returns Heal on the first treat touched and skips the
     * hazard check that tick, so a tick heals at most one tier and never both
     * heals and takes a hit. Mirror that: one heal, break, and gate hazards on
     * not having healed. */
    healed = 0;
    for (i = 0; i < r->course.treat_count; i++) {
        P3RunTreat *tr = &r->course.treats[i];
        if (tr->taken) {
            continue;
        }
        if (boxes_overlap(p->x, p->y, P3_RUN_PLAYER_W, P3_RUN_PLAYER_H, tr->x, tr->y, tr->w, tr->h)) {
            tr->taken = 1;
            healed = 1;
            if (r->fidelity < P3_RUN_MAX_FIDELITY) {
                r->fidelity++;
                r->event_heal = 1;
            } else if (r->practice) {
                /* Boundary showcase: consume the fourth treat and display the
                 * level 4 GOOD BOY card without exceeding max fidelity. */
                r->event_heal = 1;
            }
            break;
        }
    }

    /* --- hazards + birds hurt (gated by i-frames, skipped on a heal tick) --- */
    if (!healed && r->invuln == 0) {
        int hit = 0;
        for (i = 0; i < r->course.obstacle_count && !hit; i++) {
            P3RunObstacle *o = &r->course.obstacles[i];
            if (boxes_overlap(p->x, p->y, P3_RUN_PLAYER_W, P3_RUN_PLAYER_H, o->x, o->y, o->w, o->h)) {
                hit = 1;
            }
        }
        for (i = 0; i < r->course.bird_count && !hit; i++) {
            P3RunBird *b = &r->course.birds[i];
            if (boxes_overlap(p->x, p->y, P3_RUN_PLAYER_W, P3_RUN_PLAYER_H, b->x, b->y, b->w, b->h)) {
                hit = 1;
            }
        }
        if (hit) {
            apply_hit(r);
        }
    }
    /* A fatal hit (DOWNED) ends the run this tick; like scamper breaking before
     * the score update, don't score/advance the camera or frame on that tick. */
    if (r->outcome != P3_RUN_RUNNING) {
        return;
    }

    /* --- pristine multiplier + distance score (sub-pixel, like scamper) --- */
    if (r->fidelity >= P3_RUN_MAX_FIDELITY) {
        r->pristine++;
    } else {
        r->pristine = 0;
    }
    {
        p3_fixed dx = p->x - x0_fixed;
        if (dx > 0) {
            p3_fixed dx_tiles = p3_fixed_div(dx, p3_fixed_from_int(P3_RUN_TILE));
            r->score_frac += p3_fixed_mul(dx_tiles, pristine_mult(r->pristine));
            while (r->score_frac >= P3_FP_ONE) {
                r->score++;
                r->score_frac -= P3_FP_ONE;
            }
        }
    }

    /* --- camera follows, never backtracks --- */
    {
        int32_t target = p3_fixed_floor(p->x) - CAMERA_LEFT_MARGIN;
        if (target > r->camera_x) {
            r->camera_x = target;
        }
        if (r->camera_x < 0) {
            r->camera_x = 0;
        }
    }

    /* --- seamless practice loop: wrap the player + camera back by a whole number
     * of tiles once near the end. Both endpoints sit in identical empty flat
     * runway, so subtracting the same delta from player and camera is invisible;
     * treats re-arm so the training area repeats endlessly. --- */
    if (r->loop && p3_fixed_floor(p->x) >= r->loop_wrap_x_px) {
        uint16_t t;
        p->x -= p3_fixed_from_int(r->loop_delta_px);
        r->camera_x -= r->loop_delta_px;
        if (r->camera_x < 0) {
            r->camera_x = 0;
        }
        /* Keep the parallax backdrop scrolling continuously across the wrap: the
         * foreground teleports over identical runway (invisible), but the
         * distant skyline pans on unbroken so it doesn't pop. */
        r->loop_shift += r->loop_delta_px;
        for (t = 0; t < r->course.treat_count; t++) {
            r->course.treats[t].taken = 0u;
        }
    }

    r->frame++;
}

/* ------------------------------------------------------------------ *
 * State hash (FNV-1a over the deterministic fields).
 * ------------------------------------------------------------------ */
static uint32_t fnv_u32(uint32_t h, uint32_t v)
{
    int i;
    for (i = 0; i < 4; i++) {
        h ^= (v >> (i * 8)) & 0xFFu;
        h *= 16777619u;
    }
    return h;
}

uint32_t p3_runner_state_hash(const P3Runner *r)
{
    uint32_t h = 2166136261u;
    uint16_t i;

    h = fnv_u32(h, r->frame);
    h = fnv_u32(h, (uint32_t)r->player.x);
    h = fnv_u32(h, (uint32_t)r->player.y);
    h = fnv_u32(h, (uint32_t)r->player.vx);
    h = fnv_u32(h, (uint32_t)r->player.vy);
    h = fnv_u32(h, (uint32_t)r->player.grounded |
                       ((uint32_t)r->player.jumping << 8) |
                       ((uint32_t)r->player.air_jumps << 16));
    h = fnv_u32(h, r->score);
    h = fnv_u32(h, (uint32_t)r->score_frac);
    h = fnv_u32(h, r->pristine);
    h = fnv_u32(h, (uint32_t)r->invuln | ((uint32_t)r->fidelity << 16) | ((uint32_t)r->outcome << 24));
    h = fnv_u32(h, (uint32_t)r->camera_x);
    /* Cover the remaining sim-affecting state so a host/PS1 divergence in a
     * timer or pickup flag is caught immediately, not only once it propagates
     * into position/score a tick later. */
    h = fnv_u32(h, (uint32_t)r->player.coyote |
                       ((uint32_t)r->player.buffer << 8) |
                       ((uint32_t)r->player.did_double << 16));
    h = fnv_u32(h, (uint32_t)r->difficulty | ((uint32_t)r->practice << 8));
    {
        uint32_t taken = 0u;
        for (i = 0; i < r->course.treat_count; i++) {
            taken = (taken * 31u) + (r->course.treats[i].taken ? 1u : 0u);
        }
        h = fnv_u32(h, taken);
    }
    h = fnv_u32(h, (uint32_t)r->course.treat_count |
                       ((uint32_t)r->course.obstacle_count << 16));
    h = fnv_u32(h, r->course.bird_count);
    for (i = 0; i < r->course.bird_count; i++) {
        h = fnv_u32(h, (uint32_t)r->course.birds[i].x);
        h = fnv_u32(h, (uint32_t)r->course.birds[i].y);
    }
    return h;
}
