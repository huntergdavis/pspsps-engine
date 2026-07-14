#ifndef P3_RUNNER_H
#define P3_RUNNER_H

/*
 * pspsps runner core — a fixed-point port of the scamper "zoomies" rooftop
 * infinite-runner. Auto-run right at a rising speed; jump is the only input;
 * graphics fidelity is the health bar (a hit tears a tier down, a hit at the
 * lowest tier is fatal); falling into a gap ends the run. Score is distance
 * covered, boosted by a "pristine" multiplier that grows while at full fidelity.
 *
 * All simulation is deterministic integer math (see p3_fixed.h) so the host
 * harness and the PS1 target produce identical state hashes from the same seed
 * and input script. Physics feel mirrors scamper's Player model: dual gravity
 * (floaty rise / snappy fall), coyote time, jump buffering, and one air jump.
 */

#include "p3_fixed.h"

#include <stdint.h>

#define P3_RUN_TILE 16              /* world tile size in px */
#define P3_RUN_COURSE_TILES 4000    /* generated course length in tiles */
#define P3_RUN_ROWS 14              /* course height in tiles (fixed horizon) */
#define P3_RUN_PLAYER_W 12
#define P3_RUN_PLAYER_H 16
#define P3_RUN_HIT_GRACE 75u        /* i-frames after a hit, in ticks */
#define P3_RUN_MAX_FIDELITY 4u      /* tier 4 = sharpest, tier 1 = mono, 0 = dead */

/* Sized to decorate a whole COURSE_TILES course without truncation: worst case
 * is roughly one decoration per (min gap + min building) tiles. */
#define P3_RUN_MAX_OBSTACLES 640u
#define P3_RUN_MAX_TREATS 640u
#define P3_RUN_MAX_BIRDS 256u

/* Difficulty presets — scale start/max speed, ramp, building widths, densities. */
typedef enum P3RunDifficulty {
    P3_RUN_CRUISE = 0,
    P3_RUN_STANDARD,
    P3_RUN_FRANTIC,
    P3_RUN_DIFFICULTY_COUNT
} P3RunDifficulty;

/* How a run ended. RUNNING means still in progress. */
typedef enum P3RunOutcome {
    P3_RUN_RUNNING = 0,
    P3_RUN_FELL,     /* fell into a gap */
    P3_RUN_DOWNED,   /* took a hit at the lowest fidelity tier */
    P3_RUN_MAXED     /* reached the end of the course */
} P3RunOutcome;

/* A static rooftop hazard (spiky vent): touching it costs a fidelity tier. */
typedef struct P3RunObstacle {
    int32_t x;   /* px, top-left */
    int32_t y;
    int16_t w;
    int16_t h;
} P3RunObstacle;

/* A steak treat: run through it to restore one fidelity tier. */
typedef struct P3RunTreat {
    int32_t x;
    int32_t y;
    int16_t w;
    int16_t h;
    uint8_t taken;
} P3RunTreat;

/* A patrolling bird (moving hazard) oscillating over a building. */
typedef struct P3RunBird {
    int32_t home_x;  /* px, oscillation centre / anchor */
    int32_t home_y;  /* px, top-left base */
    int32_t x;       /* px, current top-left */
    int32_t y;
    int16_t w;
    int16_t h;
    uint8_t dive;    /* 1 = vertical Swoop dive, 0 = horizontal Track strafe */
} P3RunBird;

/* The generated course: a solid-tile bitmap plus decoration lists. */
typedef struct P3RunCourse {
    uint16_t width_tiles;
    uint16_t rows;
    int32_t spawn_x;   /* px, top-left */
    int32_t spawn_y;
    /* Column roof rows: solid from roof[col]..rows-1; rows means a full gap. */
    uint8_t roof[P3_RUN_COURSE_TILES];
    P3RunObstacle obstacles[P3_RUN_MAX_OBSTACLES];
    P3RunTreat treats[P3_RUN_MAX_TREATS];
    P3RunBird birds[P3_RUN_MAX_BIRDS];
    uint16_t obstacle_count;
    uint16_t treat_count;
    uint16_t bird_count;
} P3RunCourse;

/* Player physics state (fixed-point, FP=256). */
typedef struct P3RunPlayer {
    p3_fixed x;    /* px, top-left */
    p3_fixed y;
    p3_fixed vx;   /* px/s */
    p3_fixed vy;
    uint8_t grounded;
    uint8_t jumping;      /* in a held-jump ascent (gates low gravity) */
    uint8_t air_jumps;    /* remaining mid-air jumps (double jump) */
    uint8_t did_double;   /* fired an air jump this tick (for fx) */
    uint16_t coyote;      /* ticks of coyote grace left */
    uint16_t buffer;      /* ticks of buffered jump-press left */
} P3RunPlayer;

/* The whole runner state. Deterministic given (seed, difficulty, input script). */
typedef struct P3Runner {
    uint32_t frame;
    uint64_t seed;
    P3RunDifficulty difficulty;
    P3RunCourse course;
    P3RunPlayer player;
    uint32_t score;        /* distance in tiles * multiplier, integer part */
    p3_fixed score_frac;   /* fractional accumulator for score */
    uint32_t pristine;     /* ticks held at full fidelity (drives multiplier) */
    uint16_t invuln;       /* i-frames left */
    uint8_t fidelity;      /* current tier, P3_RUN_MAX_FIDELITY..0 */
    uint8_t outcome;       /* P3RunOutcome */
    uint8_t practice;      /* 1 = hazards never kill (clamp fidelity at 1); for
                            * the bespoke tutorial level. */
    uint8_t loop;          /* 1 = seamlessly wrap the course (endless practice) */
    int32_t loop_wrap_x_px;/* wrap trigger: player x (px) at/after which we wrap */
    int32_t loop_delta_px; /* px subtracted from player x + camera on wrap */
    int32_t loop_shift;    /* total px wrapped so far; added back for the parallax
                            * backdrop so it scrolls continuously across wraps */
    int32_t camera_x;      /* px, never backtracks */
    /* One-shot feedback flags for this tick. Hit/heal normally accompany a
     * fidelity change; practice also asserts them for its level-1/level-4
     * boundary showcases without exceeding the valid fidelity range. */
    uint8_t event_hit;
    uint8_t event_heal;
    uint8_t event_jumped;
    uint8_t event_double;
    uint8_t event_landed;
} P3Runner;

/* Input for one tick: jump edge, jump held, fast-fall (down) held. */
typedef struct P3RunInput {
    uint8_t jump_pressed;
    uint8_t jump_held;
    uint8_t down_held;
} P3RunInput;

/* Reset the runner, generate the course for (seed, difficulty), spawn the player. */
void p3_runner_init(P3Runner *r, uint64_t seed, P3RunDifficulty difficulty);

/* Reset the runner onto the bespoke tutorial "level 1": a flat, fall-free intro
 * with 3 power-down hazards then 3 power-up steaks (all spaced past the i-frame
 * window), then a short jumping section, then a solid finish. Non-lethal to
 * hazards (practice mode) so all four fidelity tiers can be walked down and back
 * up before any jump. Difficulty sets the auto-run speed ramp. */
void p3_runner_init_level1(P3Runner *r, P3RunDifficulty difficulty);

/* Advance one 60 Hz tick. No-op once outcome != RUNNING. */
void p3_runner_step(P3Runner *r, const P3RunInput *input);

/* Auto-run speed (px/s) at world x for a difficulty — also used by course gen. */
p3_fixed p3_runner_run_speed(P3RunDifficulty difficulty, int32_t x_px);

/* Deterministic state hash for replay/golden comparison. */
uint32_t p3_runner_state_hash(const P3Runner *r);

/* Is a course column solid at tile (tx, ty)? Out of bounds = open (fall). */
int p3_runner_is_solid(const P3RunCourse *course, int32_t tx, int32_t ty);

#endif
