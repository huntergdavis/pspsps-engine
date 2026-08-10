/*
 * Host tests for the zoomies runner core. Each check corresponds to a mechanic
 * or a red-team finding, so this file doubles as a regression guard for the
 * hardening pass.
 */
#include "p3_runner.h"
#include "p3_runner_render.h"
#include "p3_runner_shell.h"
#include "p3_render.h"
#include "p3_input.h"

#include <stdio.h>
#include <string.h>

static int failures = 0;

#define EXPECT_TRUE(expr) do { \
    if (!(expr)) { \
        fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #expr); \
        failures++; \
    } \
} while (0)

static void expect_shell_sfx(const P3RunnerShell *shell, const char *id)
{
    EXPECT_TRUE(shell->audio.count == 1u);
    EXPECT_TRUE(shell->audio.overflowed == 0u);
    if (shell->audio.count == 1u) {
        EXPECT_TRUE(shell->audio.events[0].type == P3_AUDIO_SFX);
        EXPECT_TRUE(strcmp(shell->audio.events[0].id, id) == 0);
        EXPECT_TRUE(shell->audio.events[0].volume == P3_AUDIO_VOLUME_MAX);
        EXPECT_TRUE(shell->audio.events[0].pan == 0);
    }
}

static void expect_shell_sfx_empty(const P3RunnerShell *shell)
{
    EXPECT_TRUE(shell->audio.count == 0u);
    EXPECT_TRUE(shell->audio.overflowed == 0u);
}

static void set_input(P3RunInput *in, int pressed, int held, int down)
{
    in->jump_pressed = (uint8_t)pressed;
    in->jump_held = (uint8_t)held;
    in->down_held = (uint8_t)down;
}

static p3_fixed scale_pace_70_percent(p3_fixed speed)
{
    return (p3_fixed)(((int64_t)speed * 7) / 10);
}

/* Each preset keeps the global 70% pace scale, but now starts slower, tops out
 * lower, and takes longer to reach its ceiling. */
static void test_horizontal_pace_rebalance(void)
{
    P3Runner practice;
    P3RunInput input;
    p3_fixed start[P3_RUN_DIFFICULTY_COUNT];
    p3_fixed middle[P3_RUN_DIFFICULTY_COUNT];
    p3_fixed finish[P3_RUN_DIFFICULTY_COUNT];
    const int32_t ramp[P3_RUN_DIFFICULTY_COUNT] = {8000, 7000, 6000};
    const int32_t base_start[P3_RUN_DIFFICULTY_COUNT] = {150, 180, 215};
    const int32_t base_finish[P3_RUN_DIFFICULTY_COUNT] = {230, 300, 390};
    int d;

    for (d = 0; d < P3_RUN_DIFFICULTY_COUNT; d++) {
        p3_fixed expected_middle = p3_fixed_from_int(base_start[d]) +
            p3_fixed_mul(
                p3_fixed_from_int(base_finish[d] - base_start[d]),
                P3_FP_ONE / 2
            );
        start[d] = p3_runner_run_speed((P3RunDifficulty)d, 0);
        middle[d] = p3_runner_run_speed((P3RunDifficulty)d, ramp[d] / 2);
        finish[d] = p3_runner_run_speed((P3RunDifficulty)d, ramp[d]);
        EXPECT_TRUE(start[d] == scale_pace_70_percent(
            p3_fixed_from_int(base_start[d])));
        EXPECT_TRUE(middle[d] == scale_pace_70_percent(expected_middle));
        EXPECT_TRUE(finish[d] == scale_pace_70_percent(
            p3_fixed_from_int(base_finish[d])));
    }
    EXPECT_TRUE(start[P3_RUN_CRUISE] < start[P3_RUN_STANDARD]);
    EXPECT_TRUE(start[P3_RUN_STANDARD] < start[P3_RUN_FRANTIC]);
    EXPECT_TRUE(middle[P3_RUN_CRUISE] < middle[P3_RUN_STANDARD]);
    EXPECT_TRUE(middle[P3_RUN_STANDARD] < middle[P3_RUN_FRANTIC]);
    EXPECT_TRUE(finish[P3_RUN_CRUISE] < finish[P3_RUN_STANDARD]);
    EXPECT_TRUE(finish[P3_RUN_STANDARD] < finish[P3_RUN_FRANTIC]);
    EXPECT_TRUE(p3_runner_run_speed((P3RunDifficulty)99, 0) ==
                start[P3_RUN_CRUISE]);

    p3_runner_init(&practice, 1u, (P3RunDifficulty)99);
    EXPECT_TRUE(practice.difficulty == P3_RUN_CRUISE);
    p3_runner_init_level1(&practice, (P3RunDifficulty)99);
    EXPECT_TRUE(practice.difficulty == P3_RUN_CRUISE);

    p3_runner_init_level1(&practice, P3_RUN_STANDARD);
    EXPECT_TRUE(practice.player.vx == scale_pace_70_percent(
        p3_fixed_from_int(160)));
    {
        p3_fixed x_before = practice.player.x;
        set_input(&input, 0, 0, 0);
        for (d = 0; d < P3_TICKS_PER_SEC; d++) {
            p3_runner_step(&practice, &input);
        }
        EXPECT_TRUE(practice.player.x - x_before ==
                    P3_TICKS_PER_SEC * p3_fixed_per_tick(practice.player.vx));
    }
}

/* Low-stress generation has bounded gaps, genuinely quiet stretches, and a
 * difficulty ordering that is visible in aggregate rather than only in labels. */
static void test_low_stress_course_pressure(void)
{
    const int gap_limit[P3_RUN_DIFFICULTY_COUNT] = {2, 3, 4};
    uint64_t gap_tiles[P3_RUN_DIFFICULTY_COUNT] = {0u};
    uint64_t bad_encounters[P3_RUN_DIFFICULTY_COUNT] = {0u};
    uint64_t treats[P3_RUN_DIFFICULTY_COUNT] = {0u};
    int d;

    for (d = 0; d < P3_RUN_DIFFICULTY_COUNT; d++) {
        uint64_t seed;
        for (seed = 1u; seed <= 100u; seed++) {
            P3Runner r;
            int gap_run = 0;
            int tx;
            uint16_t i;

            p3_runner_init(&r, seed, (P3RunDifficulty)d);
            EXPECT_TRUE(r.course.roof[0] == 10u);
            for (tx = 0; tx < (int)r.course.width_tiles; tx++) {
                if (r.course.roof[tx] >= r.course.rows) {
                    gap_run++;
                    gap_tiles[d]++;
                    EXPECT_TRUE(gap_run <= gap_limit[d]);
                } else {
                    gap_run = 0;
                    EXPECT_TRUE(r.course.roof[tx] >= 9u);
                    EXPECT_TRUE(r.course.roof[tx] <= 11u);
                }
            }

            /* A static hazard always leaves four same-height roof tiles before
             * it and three after it, giving the player landing and takeoff room. */
            for (i = 0u; i < r.course.obstacle_count; i++) {
                int col = (p3_fixed_floor(r.course.obstacles[i].x) - 2) /
                          P3_RUN_TILE;
                int roof = r.course.roof[col];
                int n;
                for (n = 1; n <= 4; n++) {
                    EXPECT_TRUE(col - n >= 0);
                    if (col - n >= 0) {
                        EXPECT_TRUE(r.course.roof[col - n] == roof);
                    }
                }
                for (n = 1; n <= 3; n++) {
                    EXPECT_TRUE(col + n < (int)r.course.width_tiles);
                    if (col + n < (int)r.course.width_tiles) {
                        EXPECT_TRUE(r.course.roof[col + n] == roof);
                    }
                }
            }

            EXPECT_TRUE(r.course.obstacle_count <= P3_RUN_MAX_OBSTACLES);
            EXPECT_TRUE(r.course.treat_count <= P3_RUN_MAX_TREATS);
            EXPECT_TRUE(r.course.bird_count <= P3_RUN_MAX_BIRDS);
            bad_encounters[d] += r.course.obstacle_count + r.course.bird_count;
            treats[d] += r.course.treat_count;
        }
    }

    EXPECT_TRUE(gap_tiles[P3_RUN_CRUISE] < gap_tiles[P3_RUN_STANDARD]);
    EXPECT_TRUE(gap_tiles[P3_RUN_STANDARD] < gap_tiles[P3_RUN_FRANTIC]);
    EXPECT_TRUE(bad_encounters[P3_RUN_CRUISE] <
                bad_encounters[P3_RUN_STANDARD]);
    EXPECT_TRUE(bad_encounters[P3_RUN_STANDARD] <
                bad_encounters[P3_RUN_FRANTIC]);
    EXPECT_TRUE(treats[P3_RUN_CRUISE] > bad_encounters[P3_RUN_CRUISE]);
}

/* Peak height (px above spawn) reached over `ticks`, given a jump policy. */
static int jump_peak(int hold, int second_press_tick)
{
    P3Runner r;
    P3RunInput in;
    int spawn_top;
    int peak;
    int i;

    p3_runner_init(&r, 7u, P3_RUN_STANDARD);
    spawn_top = p3_fixed_floor(r.player.y);
    peak = spawn_top;
    for (i = 0; i < 80 && r.outcome == P3_RUN_RUNNING; i++) {
        set_input(&in, i == 0 || i == second_press_tick, hold ? 1 : (i == 0), 0);
        p3_runner_step(&r, &in);
        if (p3_fixed_floor(r.player.y) < peak) {
            peak = p3_fixed_floor(r.player.y);
        }
    }
    return spawn_top - peak;
}

/* The runner feel: variable jump height and a double jump. */
static void test_jump_feel(void)
{
    int tap = jump_peak(0, -1);
    int hold = jump_peak(1, -1);
    int dbl = jump_peak(0, 20);

    EXPECT_TRUE(hold > tap + 8);      /* holding jumps meaningfully higher */
    EXPECT_TRUE(dbl > tap + 8);       /* a mid-air second jump extends the arc */
    EXPECT_TRUE(tap > 8);             /* even a tap leaves the ground */
}

/* Coyote grace: after leaving a ledge without jumping, a jump still launches
 * for a few airborne ticks (true coyote window, excluding the ground tick). */
static void test_coyote_grace(void)
{
    P3Runner r;
    P3RunInput in;
    int prev_grounded = 1;
    int coyote_ticks = 0;
    int i;

    p3_runner_init(&r, 7u, P3_RUN_STANDARD);
    for (i = 0; i < 200; i++) {
        int start_airborne = !prev_grounded;
        set_input(&in, 0, 0, 0);
        p3_runner_step(&r, &in);
        if (start_airborne && r.player.coyote > 0u) {
            coyote_ticks++;
        }
        if (prev_grounded == 0 && r.player.grounded) {
            break;
        }
        prev_grounded = r.player.grounded;
        if (r.outcome != P3_RUN_RUNNING) {
            break;
        }
    }
    EXPECT_TRUE(coyote_ticks == 5); /* matches scamper's 0.09s fractional window */
}

/* Auto-run with no input eventually falls into a gap. */
static void test_autorun_falls(void)
{
    P3Runner r;
    P3RunInput in;
    int i;

    p3_runner_init(&r, 7u, P3_RUN_STANDARD);
    set_input(&in, 0, 0, 0);
    for (i = 0; i < 6000 && r.outcome == P3_RUN_RUNNING; i++) {
        p3_runner_step(&r, &in);
    }
    EXPECT_TRUE(r.outcome == P3_RUN_FELL);
    EXPECT_TRUE(r.score >= 3u); /* clears some opening roof before falling */
}

/* Same seed + input script -> identical state hash (host/PS1 replay safety). */
static void test_determinism(void)
{
    P3Runner a;
    P3Runner b;
    P3RunInput in;
    int i;

    p3_runner_init(&a, 1234u, P3_RUN_CRUISE);
    p3_runner_init(&b, 1234u, P3_RUN_CRUISE);
    for (i = 0; i < 500; i++) {
        set_input(&in, (i % 17) == 0, (i % 17) < 7, (i % 40) > 35);
        p3_runner_step(&a, &in);
        p3_runner_step(&b, &in);
    }
    EXPECT_TRUE(p3_runner_state_hash(&a) == p3_runner_state_hash(&b));
    EXPECT_TRUE(a.frame == b.frame);
}

/* Every generated course ends on solid ground, so P3_RUN_MAXED is reachable. */
static void test_finish_reachable(void)
{
    int d;
    uint64_t s;
    int bottomless = 0;

    for (d = 0; d < P3_RUN_DIFFICULTY_COUNT; d++) {
        for (s = 1; s <= 200u; s++) {
            P3Runner r;
            int last;
            p3_runner_init(&r, s, (P3RunDifficulty)d);
            last = (int)r.course.width_tiles - 1;
            if (!(r.course.roof[last] < r.course.rows)) {
                bottomless++;
            }
        }
    }
    EXPECT_TRUE(bottomless == 0);
}

/* Dropping the runner onto the finish platform yields MAXED, not FELL. */
static void test_maxed_fires(void)
{
    P3Runner r;
    P3RunInput in;
    int last;
    int i;

    p3_runner_init(&r, 7u, P3_RUN_STANDARD);
    last = (int)r.course.width_tiles - 3;
    r.player.x = p3_fixed_from_int(last * P3_RUN_TILE);
    r.player.y = p3_fixed_from_int((int)r.course.roof[last] * P3_RUN_TILE - P3_RUN_PLAYER_H);
    r.player.vy = 0;
    set_input(&in, 0, 0, 0);
    for (i = 0; i < 400 && r.outcome == P3_RUN_RUNNING; i++) {
        p3_runner_step(&r, &in);
    }
    EXPECT_TRUE(r.outcome == P3_RUN_MAXED);
}

/* Fidelity is the health bar: four hits walk the tiers down and the tier-1 hit
 * is fatal. Driven synthetically on a flat, decoration-free course. */
static void test_fidelity_as_health(void)
{
    P3Runner r;
    P3RunInput in;
    int i;
    uint8_t seen[5];

    p3_runner_init(&r, 1u, P3_RUN_STANDARD);
    /* Flat solid roof everywhere so the player never falls. */
    for (i = 0; i < P3_RUN_COURSE_TILES; i++) {
        r.course.roof[i] = 8u;
    }
    r.course.treat_count = 0;
    r.course.bird_count = 0;
    r.player.x = p3_fixed_from_int(100);
    r.player.y = p3_fixed_from_int(8 * P3_RUN_TILE - P3_RUN_PLAYER_H);
    r.player.vy = 0;
    r.fidelity = P3_RUN_MAX_FIDELITY;

    memset(seen, 0, sizeof(seen));
    set_input(&in, 0, 0, 0);
    for (i = 0; i < 4; i++) {
        /* an obstacle right on the player, i-frames cleared, forces a hit */
        r.course.obstacle_count = 1;
        r.course.obstacles[0].x = r.player.x;
        r.course.obstacles[0].y = r.player.y;
        r.course.obstacles[0].w = P3_RUN_PLAYER_W;
        r.course.obstacles[0].h = P3_RUN_PLAYER_H;
        r.invuln = 0;
        p3_runner_step(&r, &in);
        if (r.fidelity <= P3_RUN_MAX_FIDELITY) {
            seen[r.fidelity] = 1u;
        }
    }
    EXPECT_TRUE(seen[3] && seen[2] && seen[1] && seen[0]); /* 4 -> 3 -> 2 -> 1 -> 0 */
    EXPECT_TRUE(r.outcome == P3_RUN_DOWNED);               /* tier-1 hit is fatal */
}

/* A steak restores a fidelity tier. */
static void test_treat_heals(void)
{
    P3Runner r;
    P3RunInput in;
    int i;

    p3_runner_init(&r, 1u, P3_RUN_STANDARD);
    for (i = 0; i < P3_RUN_COURSE_TILES; i++) {
        r.course.roof[i] = 8u;
    }
    r.course.obstacle_count = 0;
    r.course.bird_count = 0;
    r.player.x = p3_fixed_from_int(100);
    r.player.y = p3_fixed_from_int(8 * P3_RUN_TILE - P3_RUN_PLAYER_H);
    r.player.vy = 0;
    r.fidelity = 2u; /* damaged */
    r.course.treat_count = 1;
    r.course.treats[0].x = r.player.x;
    r.course.treats[0].y = r.player.y;
    r.course.treats[0].w = P3_RUN_PLAYER_W;
    r.course.treats[0].h = P3_RUN_PLAYER_H;
    r.course.treats[0].taken = 0;
    set_input(&in, 0, 0, 0);
    p3_runner_step(&r, &in);
    EXPECT_TRUE(r.fidelity == 3u);
    EXPECT_TRUE(r.event_heal == 1u);
    EXPECT_TRUE(r.course.treats[0].taken == 1u);

    /* At full fidelity a bone remains a reward and wins same-field collision
     * priority over a hazard, even in Endless where fidelity cannot increase. */
    r.practice = 0u;
    r.fidelity = P3_RUN_MAX_FIDELITY;
    r.invuln = 0u;
    r.course.treats[0].x = r.player.x;
    r.course.treats[0].y = r.player.y;
    r.course.treats[0].taken = 0u;
    r.course.obstacle_count = 1u;
    r.course.obstacles[0].x = r.player.x;
    r.course.obstacles[0].y = r.player.y;
    r.course.obstacles[0].w = P3_RUN_PLAYER_W;
    r.course.obstacles[0].h = P3_RUN_PLAYER_H;
    p3_runner_step(&r, &in);
    EXPECT_TRUE(r.fidelity == P3_RUN_MAX_FIDELITY);
    EXPECT_TRUE(r.event_heal == 1u);
    EXPECT_TRUE(r.event_hit == 0u);
    EXPECT_TRUE(r.course.treats[0].taken == 1u);
}

/* The guaranteed finish platform must never trap a grounded auto-runner: put
 * the player on the last solid ground leading into the finish and, with no jump
 * input, the run must always terminate (never stay RUNNING forever). Guards the
 * flush-taller-wall soft-lock. */
static void test_finish_no_softlock(void)
{
    int d;
    uint64_t s;
    int stuck = 0;

    for (d = 0; d < P3_RUN_DIFFICULTY_COUNT; d++) {
        for (s = 1; s <= 300u; s++) {
            P3Runner r;
            P3RunInput in;
            int start;
            int ac;
            int i;

            p3_runner_init(&r, s, (P3RunDifficulty)d);
            start = (int)r.course.width_tiles - 8;
            ac = -1;
            for (i = start - 1; i >= 0; i--) {
                if (r.course.roof[i] < r.course.rows) {
                    ac = i;
                    break;
                }
            }
            if (ac < 0) {
                continue;
            }
            r.player.x = p3_fixed_from_int(ac * P3_RUN_TILE);
            r.player.y = p3_fixed_from_int((int)r.course.roof[ac] * P3_RUN_TILE - P3_RUN_PLAYER_H);
            r.player.vx = 0;
            r.player.vy = 0;
            r.player.grounded = 1u;
            set_input(&in, 0, 0, 0);
            for (i = 0; i < 8000 && r.outcome == P3_RUN_RUNNING; i++) {
                p3_runner_step(&r, &in);
            }
            if (r.outcome == P3_RUN_RUNNING) {
                stuck++;
            }
        }
    }
    EXPECT_TRUE(stuck == 0); /* no seed leaves a never-jump runner stuck at the finish */
}

/* Once a run has ended, step() is a true no-op: the state hash must not change
 * on further calls (guards the did_double-in-hash reset ordering). */
static void test_post_end_is_noop(void)
{
    P3Runner r;
    P3RunInput in;
    int i;
    uint32_t h_end;

    p3_runner_init(&r, 4274u, P3_RUN_STANDARD);
    for (i = 0; i < 6000 && r.outcome == P3_RUN_RUNNING; i++) {
        set_input(&in, 1, 1, 0); /* mash jump so a run can end on an air-jump tick */
        p3_runner_step(&r, &in);
    }
    EXPECT_TRUE(r.outcome != P3_RUN_RUNNING);
    h_end = p3_runner_state_hash(&r);
    for (i = 0; i < 5; i++) {
        set_input(&in, 1, 1, 0);
        p3_runner_step(&r, &in);
        EXPECT_TRUE(p3_runner_state_hash(&r) == h_end);
    }
}

/* The render adapter builds a valid, non-overflowing list with the expected
 * command kinds, both mid-run and on the end-of-run banner. */
static void test_render_list(void)
{
    P3Runner r;
    P3RunInput in;
    P3RenderList list;
    int i;
    int has_clear = 0;
    int has_sprite = 0;
    int has_text = 0;

    p3_runner_init(&r, 7u, P3_RUN_STANDARD);
    set_input(&in, 0, 0, 0);
    for (i = 0; i < 30; i++) {
        p3_runner_step(&r, &in);
    }
    p3_runner_build_render_list(
        &r, &list, 0u, P3_RENDER_SPRITE_MUNCHII_OUTLINE_WHITE
    );
    EXPECT_TRUE(list.count > 0u);
    EXPECT_TRUE(list.overflowed == 0u);
    EXPECT_TRUE(list.count <= P3_RENDER_CAPACITY);
    for (i = 0; i < (int)list.count; i++) {
        if (list.commands[i].type == P3_RENDER_CLEAR) has_clear = 1;
        if (list.commands[i].type == P3_RENDER_SPRITE) has_sprite = 1;
        if (list.commands[i].type == P3_RENDER_TEXT) has_text = 1;
    }
    EXPECT_TRUE(has_clear);  /* sky */
    EXPECT_TRUE(has_sprite); /* at least the player */
    EXPECT_TRUE(has_text);   /* HUD score */

    /* Never overflow the 512-command list, at any camera position, any tier. */
    p3_runner_init(&r, 3u, P3_RUN_FRANTIC);
    for (i = 0; i < 4000 && r.outcome == P3_RUN_RUNNING; i++) {
        set_input(&in, (i % 11) == 0, (i % 11) < 6, 0);
        p3_runner_step(&r, &in);
        p3_runner_build_render_list(
            &r, &list, (uint32_t)i,
            P3_RENDER_SPRITE_MUNCHII_OUTLINE_WHITE
        );
        EXPECT_TRUE(list.overflowed == 0u);
        EXPECT_TRUE(list.count <= P3_RENDER_CAPACITY);
    }
}

/* Distant buildings keep their existing roof silhouettes but extend below the
 * screen, so lowering the playable rooftops cannot expose floating body edges. */
static void test_skyline_extends_below_screen(void)
{
    P3Runner r;
    P3RenderList list;
    int fidelity;

    p3_runner_init_level1(&r, P3_RUN_CRUISE);
    for (fidelity = 1; fidelity <= 4; fidelity++) {
        int body_count = 0;
        uint32_t i;

        r.fidelity = (uint8_t)fidelity;
        p3_runner_build_render_list(
            &r, &list, 0u, P3_RENDER_SPRITE_MUNCHII_OUTLINE_NONE
        );
        for (i = 0u; i < list.count; i++) {
            const P3RenderCommand *command = &list.commands[i];
            if (command->type != P3_RENDER_RECT ||
                    (command->flags & P3_RENDER_LAYER_BACKDROP) == 0u) {
                continue;
            }
            if (command->w > 2) {
                EXPECT_TRUE(command->y + command->h == 240 + P3_RUN_TILE);
                body_count++;
            } else {
                EXPECT_TRUE(command->y + command->h <= 240);
            }
        }
        EXPECT_TRUE(body_count > 0);
        EXPECT_TRUE(list.overflowed == 0u);
    }
}

static const P3RenderCommand *find_building_screen_x(const P3RenderList *list,
                                                     int16_t screen_x)
{
    uint32_t i;
    for (i = 0u; i < list->count; i++) {
        if (list->commands[i].type == P3_RENDER_BUILDING_COLUMN &&
                list->commands[i].x == screen_x) {
            return &list->commands[i];
        }
    }
    return 0;
}

static const P3RenderCommand *find_first_command(const P3RenderList *list,
                                                  P3RenderCommandType type,
                                                  const char *id)
{
    uint32_t i;
    for (i = 0u; i < list->count; i++) {
        const P3RenderCommand *command = &list->commands[i];
        if (command->type == type &&
                (id == 0 || strcmp(command->id, id) == 0)) {
            return command;
        }
    }
    return 0;
}

/* The lower practice roof is framed inside every approved TV opening without
 * changing simulation geometry between fidelities. */
static void test_viewport_vertical_framing(void)
{
    const int16_t y_offset[4] = {-12, -8, 0, 0};
    const int16_t player_x[4] = {96, 120, 96, 96};
    const int16_t hole_top[4] = {72, 51, 42, 0};
    const int16_t hole_bottom[4] = {171, 176, 180, 240};
    P3Runner r;
    P3RenderList list;
    int fidelity;

    p3_runner_init_level1(&r, P3_RUN_CRUISE);
    EXPECT_TRUE(r.course.roof[0] == 11u);
    EXPECT_TRUE(r.course.spawn_y == p3_fixed_from_int(160));
    EXPECT_TRUE(r.player.y == p3_fixed_from_int(160));

    /* Put one of each roof item beside Munchii so all relevant commands share
     * the same camera frame and can be checked together. */
    r.course.obstacles[0].x = r.player.x + p3_fixed_from_int(32);
    r.course.obstacles[0].y = p3_fixed_from_int(11 * P3_RUN_TILE - 14);
    r.course.treats[0].x = r.player.x + p3_fixed_from_int(48);
    r.course.treats[0].y = p3_fixed_from_int(11 * P3_RUN_TILE - 14);
    r.course.treats[0].taken = 0u;

    for (fidelity = 1; fidelity <= 4; fidelity++) {
        const P3RenderCommand *building;
        const P3RenderCommand *player;
        const P3RenderCommand *hazard;
        const P3RenderCommand *treat;
        int index = fidelity - 1;

        r.fidelity = (uint8_t)fidelity;
        p3_runner_build_render_list(
            &r, &list, 0u, P3_RENDER_SPRITE_MUNCHII_OUTLINE_WHITE
        );
        building = find_first_command(
            &list, P3_RENDER_BUILDING_COLUMN, 0
        );
        player = find_first_command(&list, P3_RENDER_SPRITE, "munchii");
        hazard = find_first_command(&list, P3_RENDER_SPRITE, "prickle");
        treat = find_first_command(&list, P3_RENDER_SPRITE, "steak");

        EXPECT_TRUE(building != 0);
        EXPECT_TRUE(player != 0);
        EXPECT_TRUE(hazard != 0);
        EXPECT_TRUE(treat != 0);
        if (building != 0) {
            EXPECT_TRUE(building->y == 176 + y_offset[index]);
            EXPECT_TRUE(building->h == 48);
        }
        if (player != 0) {
            EXPECT_TRUE(player->x == player_x[index]);
            EXPECT_TRUE(player->y == 160 + y_offset[index]);
            EXPECT_TRUE(player->y >= hole_top[index]);
            EXPECT_TRUE(player->y + P3_RUN_PLAYER_H <= hole_bottom[index]);
        }
        if (hazard != 0) {
            EXPECT_TRUE(hazard->y == 162 + y_offset[index]);
            EXPECT_TRUE(hazard->y - 2 >= hole_top[index]);
            EXPECT_TRUE(hazard->y + 14 <= hole_bottom[index]);
        }
        if (treat != 0) {
            EXPECT_TRUE(treat->y == 162 + y_offset[index]);
            EXPECT_TRUE(treat->y - 2 >= hole_top[index]);
            EXPECT_TRUE(treat->y + 14 <= hole_bottom[index]);
        }
        EXPECT_TRUE(list.overflowed == 0u);
    }
}

/* Building art derives exposed edge flags from the unchanged roof collision
 * array, and carries stable continuous pattern keys rather than screen positions. */
static void test_building_column_render_commands(void)
{
    P3Runner r;
    P3RenderList list;
    P3RenderList wrapped_list;
    const P3RenderCommand *command;

    p3_runner_init_level1(&r, P3_RUN_STANDARD);
    r.camera_x = 0;
    p3_runner_build_render_list(
        &r, &list, 0u, P3_RENDER_SPRITE_MUNCHII_OUTLINE_WHITE
    );
    command = find_building_screen_x(&list, 0);
    EXPECT_TRUE(command != 0);
    if (command != 0) {
        EXPECT_TRUE(command->color == 0u);
        EXPECT_TRUE((command->flags & P3_RENDER_BUILDING_EDGE_LEFT) != 0u);
        EXPECT_TRUE((command->flags & P3_RENDER_BUILDING_EDGE_RIGHT) == 0u);
        EXPECT_TRUE(command->x == 0);
    }
    command = find_building_screen_x(&list, P3_RUN_TILE);
    EXPECT_TRUE(command != 0);
    if (command != 0) {
        EXPECT_TRUE(command->color == 1u);
        EXPECT_TRUE((command->flags &
                     (P3_RENDER_BUILDING_EDGE_LEFT |
                      P3_RENDER_BUILDING_EDGE_RIGHT)) == 0u);
    }

    /* A gap exposes the two neighboring building sides. */
    r.course.roof[5] = (uint8_t)r.course.rows;
    p3_runner_build_render_list(
        &r, &list, 0u, P3_RENDER_SPRITE_MUNCHII_OUTLINE_WHITE
    );
    command = find_building_screen_x(&list, 4 * P3_RUN_TILE);
    EXPECT_TRUE(command != 0);
    if (command != 0) {
        EXPECT_TRUE(command->color == 4u);
        EXPECT_TRUE((command->flags & P3_RENDER_BUILDING_EDGE_RIGHT) != 0u);
    }
    command = find_building_screen_x(&list, 6 * P3_RUN_TILE);
    EXPECT_TRUE(command != 0);
    if (command != 0) {
        EXPECT_TRUE(command->color == 6u);
        EXPECT_TRUE((command->flags & P3_RENDER_BUILDING_EDGE_LEFT) != 0u);
    }

    /* A one-column height change exposes both of its sides. */
    r.course.roof[5] = r.course.roof[4];
    r.course.roof[10] = (uint8_t)(r.course.roof[9] - 1u);
    p3_runner_build_render_list(
        &r, &list, 0u, P3_RENDER_SPRITE_MUNCHII_OUTLINE_WHITE
    );
    command = find_building_screen_x(&list, 10 * P3_RUN_TILE);
    EXPECT_TRUE(command != 0);
    if (command != 0) {
        EXPECT_TRUE(command->color == 0u);
        EXPECT_TRUE((command->flags & P3_RENDER_BUILDING_EDGE_LEFT) != 0u);
        EXPECT_TRUE((command->flags & P3_RENDER_BUILDING_EDGE_RIGHT) != 0u);
    }

    /* Camera movement changes only screen x; the stable world seed remains 6. */
    r.course.roof[10] = r.course.roof[9];
    r.camera_x = P3_RUN_TILE;
    p3_runner_build_render_list(
        &r, &list, 0u, P3_RENDER_SPRITE_MUNCHII_OUTLINE_WHITE
    );
    command = find_building_screen_x(&list, 5 * P3_RUN_TILE);
    EXPECT_TRUE(command != 0);
    if (command != 0) {
        EXPECT_TRUE(command->color == 6u);
        EXPECT_TRUE(command->x == (int16_t)(5 * P3_RUN_TILE));
    }

    /* Practice subtracts 276 local tiles at its seamless wrap. The same flat
     * runway column at the same screen x must retain its facade pattern key. */
    r.camera_x = 294 * P3_RUN_TILE;
    r.loop_shift = 0;
    p3_runner_build_render_list(
        &r, &list, 0u, P3_RENDER_SPRITE_MUNCHII_OUTLINE_WHITE
    );
    command = find_building_screen_x(&list, 96);
    EXPECT_TRUE(command != 0);
    if (command != 0) {
        EXPECT_TRUE(command->color == 0u);
    }
    r.camera_x = 18 * P3_RUN_TILE;
    r.loop_shift = 276 * P3_RUN_TILE;
    p3_runner_build_render_list(
        &r, &wrapped_list, 0u,
        P3_RENDER_SPRITE_MUNCHII_OUTLINE_WHITE
    );
    command = find_building_screen_x(&wrapped_list, 96);
    EXPECT_TRUE(command != 0);
    if (command != 0) {
        EXPECT_TRUE(command->color == 0u);
    }
    {
        uint32_t i;
        for (i = 0u; i < list.count; i++) {
            const P3RenderCommand *before = &list.commands[i];
            const P3RenderCommand *after;
            if (before->type != P3_RENDER_BUILDING_COLUMN) {
                continue;
            }
            after = find_building_screen_x(&wrapped_list, before->x);
            EXPECT_TRUE(after != 0);
            if (after != 0) {
                EXPECT_TRUE(after->y == before->y);
                EXPECT_TRUE(after->h == before->h);
                EXPECT_TRUE(after->color == before->color);
                EXPECT_TRUE(after->flags == before->flags);
            }
        }
    }
    EXPECT_TRUE(list.overflowed == 0u);
    EXPECT_TRUE(wrapped_list.overflowed == 0u);
}

/* The practice area: flat (no falls), 4 power-downs then 4 power-ups, non-lethal,
 * looping endlessly and seamlessly. */
static void test_practice(void)
{
    P3Runner r;
    P3RunInput in;
    int c;
    int all_flat = 1;
    int reached_lowest = 0;
    int healed_back = 0;
    int32_t course_end;
    int i;

    p3_runner_init_level1(&r, P3_RUN_STANDARD);
    EXPECT_TRUE(r.practice == 1u);
    EXPECT_TRUE(r.loop == 1u);
    EXPECT_TRUE(r.course.obstacle_count == 4u); /* includes tier-1 OOPS preview */
    EXPECT_TRUE(r.course.treat_count == 4u);    /* includes tier-4 GOOD BOY preview */
    EXPECT_TRUE(r.course.bird_count == 0u);

    /* Flat throughout — no gaps means no falls. */
    for (c = 0; c < (int)r.course.width_tiles; c++) {
        if (r.course.roof[c] != 11u) {
            all_flat = 0;
        }
    }
    EXPECT_TRUE(all_flat);

    /* Auto-run with no jump for far longer than one course length: hazards walk
     * fidelity down to the lowest tier (never killing), steaks heal it back, and
     * the run never ends (loops instead of falling or reaching MAXED). */
    course_end = (int32_t)r.course.width_tiles * P3_RUN_TILE;
    set_input(&in, 0, 0, 0);
    for (i = 0; i < 6000; i++) {
        p3_runner_step(&r, &in);
        if (r.fidelity == 1u) {
            reached_lowest = 1;
        }
        if (reached_lowest && r.fidelity >= P3_RUN_MAX_FIDELITY) {
            healed_back = 1;
        }
        EXPECT_TRUE(p3_fixed_floor(r.player.x) < course_end); /* wraps, never runs off the end */
    }
    EXPECT_TRUE(reached_lowest);                /* power-downs degrade */
    EXPECT_TRUE(healed_back);                   /* power-ups restore */
    EXPECT_TRUE(r.outcome == P3_RUN_RUNNING);   /* endless: never FELL or MAXED */

    /* The fixed practice pace must let all power-downs register (reach tier 1)
     * at EVERY difficulty, including Frantic (the ramping speed used to skip
     * hazards inside the i-frame window there). */
    {
        int d;
        for (d = 0; d < P3_RUN_DIFFICULTY_COUNT; d++) {
            int hit_one = 0;
            p3_runner_init_level1(&r, (P3RunDifficulty)d);
            set_input(&in, 0, 0, 0);
            for (i = 0; i < 3000; i++) {
                p3_runner_step(&r, &in);
                if (r.fidelity == 1u) {
                    hit_one = 1;
                    break;
                }
            }
            EXPECT_TRUE(hit_one);
        }
    }
}

/* Practice emits one event for every source tier, including a final clamped
 * boundary preview. These event flags directly drive fidelity-dependent FX. */
static void test_practice_fidelity_boundaries(void)
{
    P3Runner r;
    P3RunInput in;
    uint8_t damage_tiers[4] = {0u};
    uint8_t heal_tiers[4] = {0u};
    int damage_count = 0;
    int heal_count = 0;
    int i;

    p3_runner_init_level1(&r, P3_RUN_STANDARD);
    set_input(&in, 0, 0, 0);
    for (i = 0; i < 3000 && r.loop_shift == 0; i++) {
        p3_runner_step(&r, &in);
        if (r.event_hit) {
            if (damage_count < (int)(sizeof(damage_tiers) / sizeof(damage_tiers[0]))) {
                damage_tiers[damage_count] = r.fidelity;
            }
            damage_count++;
        }
        if (r.event_heal) {
            if (heal_count < (int)(sizeof(heal_tiers) / sizeof(heal_tiers[0]))) {
                heal_tiers[heal_count] = r.fidelity;
            }
            heal_count++;
        }
    }

    EXPECT_TRUE(r.loop_shift != 0);
    EXPECT_TRUE(damage_count == 4);
    EXPECT_TRUE(damage_tiers[0] == 3u);
    EXPECT_TRUE(damage_tiers[1] == 2u);
    EXPECT_TRUE(damage_tiers[2] == 1u);
    EXPECT_TRUE(damage_tiers[3] == 1u);
    EXPECT_TRUE(heal_count == 4);
    EXPECT_TRUE(heal_tiers[0] == 2u);
    EXPECT_TRUE(heal_tiers[1] == 3u);
    EXPECT_TRUE(heal_tiers[2] == 4u);
    EXPECT_TRUE(heal_tiers[3] == 4u);

    /* A practice hazard touching tier 1 previews OOPS without changing tier. */
    p3_runner_init_level1(&r, P3_RUN_STANDARD);
    r.course.obstacle_count = 1u;
    r.course.treat_count = 0u;
    r.course.bird_count = 0u;
    r.fidelity = 1u;
    r.invuln = 0u;
    r.course.obstacles[0].x = r.player.x;
    r.course.obstacles[0].y = r.player.y;
    r.course.obstacles[0].w = P3_RUN_PLAYER_W;
    r.course.obstacles[0].h = P3_RUN_PLAYER_H;
    p3_runner_step(&r, &in);
    EXPECT_TRUE(r.fidelity == 1u);
    EXPECT_TRUE(r.event_hit == 1u);
    EXPECT_TRUE(r.invuln == P3_RUN_HIT_GRACE);

    /* A practice treat touching tier 4 is consumed, wins collision priority,
     * and previews GOOD BOY without changing tier. */
    p3_runner_init_level1(&r, P3_RUN_STANDARD);
    r.course.obstacle_count = 1u;
    r.course.treat_count = 1u;
    r.course.bird_count = 0u;
    r.fidelity = P3_RUN_MAX_FIDELITY;
    r.invuln = 0u;
    r.course.obstacles[0].x = r.player.x;
    r.course.obstacles[0].y = r.player.y;
    r.course.obstacles[0].w = P3_RUN_PLAYER_W;
    r.course.obstacles[0].h = P3_RUN_PLAYER_H;
    r.course.treats[0].x = r.player.x;
    r.course.treats[0].y = r.player.y;
    r.course.treats[0].w = P3_RUN_PLAYER_W;
    r.course.treats[0].h = P3_RUN_PLAYER_H;
    r.course.treats[0].taken = 0u;
    p3_runner_step(&r, &in);
    EXPECT_TRUE(r.fidelity == P3_RUN_MAX_FIDELITY);
    EXPECT_TRUE(r.event_heal == 1u);
    EXPECT_TRUE(r.event_hit == 0u);
    EXPECT_TRUE(r.course.treats[0].taken == 1u);
}

/* The front-end state machine: title -> menu -> options / play -> pause ->
 * result, plus high-score recording and non-overflowing UI render lists. */
static void shell_input(P3Input *in, uint32_t p)
{
    in->pressed = p;
    in->held = p;
    in->released = 0u;
}

static uint16_t expect_munchii_outline(const P3RenderList *list,
                                       uint16_t expected_mode)
{
    uint16_t outline_flags = 0u;
    int count = 0;
    uint32_t i;

    for (i = 0u; i < list->count; i++) {
        const P3RenderCommand *command = &list->commands[i];
        if (command->type == P3_RENDER_SPRITE &&
                (strcmp(command->id, "munchii") == 0 ||
                 strcmp(command->id, "munchii_jump") == 0)) {
            outline_flags = command->flags &
                (P3_RENDER_SPRITE_MUNCHII_OUTLINE_MASK |
                 P3_RENDER_SPRITE_MUNCHII_OUTLINE_PHASE_MASK);
            count++;
        } else if (command->type == P3_RENDER_SPRITE) {
            EXPECT_TRUE((command->flags &
                         (P3_RENDER_SPRITE_MUNCHII_OUTLINE_MASK |
                          P3_RENDER_SPRITE_MUNCHII_OUTLINE_PHASE_MASK)) == 0u);
        }
    }
    EXPECT_TRUE(count == 1);
    EXPECT_TRUE((outline_flags & P3_RENDER_SPRITE_MUNCHII_OUTLINE_MASK) ==
                expected_mode);
    return outline_flags;
}

static void test_shell(void)
{
    P3RunnerShell sh;
    P3Input in;
    P3RenderList rl;
    P3RunDifficulty d0;
    int i;
    uint8_t states[7];

    p3_runner_shell_init(&sh);
    EXPECT_TRUE(sh.state == P3RS_TITLE);
    EXPECT_TRUE(sh.difficulty == P3_RUN_CRUISE);
    EXPECT_TRUE(sh.munchii_outline_enabled == 0u);
    EXPECT_TRUE((P3_RENDER_SPRITE_FIDELITY_MASK &
                 (P3_RENDER_SPRITE_MUNCHII_OUTLINE_MASK |
                  P3_RENDER_SPRITE_MUNCHII_OUTLINE_PHASE_MASK)) == 0u);

    shell_input(&in, P3_BUTTON_START);
    p3_runner_shell_step(&sh, &in);
    EXPECT_TRUE(sh.state == P3RS_MENU);

    /* menu is PLAY / PRACTICE / OPTIONS / HIGH SCORES; OPTIONS is index 2 */
    shell_input(&in, P3_BUTTON_DOWN); p3_runner_shell_step(&sh, &in);
    EXPECT_TRUE(sh.menu_index == 1u);
    shell_input(&in, P3_BUTTON_DOWN); p3_runner_shell_step(&sh, &in);
    EXPECT_TRUE(sh.menu_index == 2u);
    shell_input(&in, P3_BUTTON_CROSS); p3_runner_shell_step(&sh, &in);
    EXPECT_TRUE(sh.state == P3RS_OPTIONS);

    d0 = sh.difficulty;
    shell_input(&in, P3_BUTTON_RIGHT); p3_runner_shell_step(&sh, &in);
    EXPECT_TRUE(sh.difficulty != d0);              /* difficulty cycles */
    shell_input(&in, P3_BUTTON_DOWN); p3_runner_shell_step(&sh, &in);
    EXPECT_TRUE(sh.options_index == 1u);           /* BACK */
    shell_input(&in, P3_BUTTON_CROSS); p3_runner_shell_step(&sh, &in);
    EXPECT_TRUE(sh.state == P3RS_MENU);

    /* PRACTICE (index 1) starts a looping practice run */
    sh.menu_index = 1u;
    shell_input(&in, P3_BUTTON_CROSS); p3_runner_shell_step(&sh, &in);
    EXPECT_TRUE(sh.state == P3RS_PLAYING);
    EXPECT_TRUE(sh.mode == P3RS_MODE_PRACTICE);
    EXPECT_TRUE(sh.runner.loop == 1u);
    p3_runner_shell_build_render_list(&sh, &rl, 1u);
    expect_munchii_outline(&rl, P3_RENDER_SPRITE_MUNCHII_OUTLINE_NONE);

    /* R1 toggles a manual white override without leaving or restarting play. */
    shell_input(&in, P3_BUTTON_R1); p3_runner_shell_step(&sh, &in);
    EXPECT_TRUE(sh.state == P3RS_PLAYING);
    EXPECT_TRUE(sh.munchii_outline_enabled == 1u);
    p3_runner_shell_build_render_list(&sh, &rl, 1u);
    expect_munchii_outline(&rl, P3_RENDER_SPRITE_MUNCHII_OUTLINE_WHITE);
    shell_input(&in, P3_BUTTON_R1); p3_runner_shell_step(&sh, &in);
    EXPECT_TRUE(sh.munchii_outline_enabled == 0u);
    p3_runner_shell_build_render_list(&sh, &rl, 1u);
    expect_munchii_outline(&rl, P3_RENDER_SPRITE_MUNCHII_OUTLINE_NONE);

    /* pause -> quit to title, then PLAY (index 0) an endless run */
    shell_input(&in, P3_BUTTON_START); p3_runner_shell_step(&sh, &in); /* pause */
    EXPECT_TRUE(sh.state == P3RS_PAUSED);
    shell_input(&in, P3_BUTTON_R1); p3_runner_shell_step(&sh, &in);
    EXPECT_TRUE(sh.state == P3RS_PAUSED);
    EXPECT_TRUE(sh.munchii_outline_enabled == 1u);
    p3_runner_shell_build_render_list(&sh, &rl, 1u);
    expect_munchii_outline(&rl, P3_RENDER_SPRITE_MUNCHII_OUTLINE_WHITE);
    shell_input(&in, P3_BUTTON_R1); p3_runner_shell_step(&sh, &in);
    EXPECT_TRUE(sh.munchii_outline_enabled == 0u);
    p3_runner_shell_build_render_list(&sh, &rl, 1u);
    expect_munchii_outline(&rl, P3_RENDER_SPRITE_MUNCHII_OUTLINE_NONE);
    sh.pause_index = 2u; /* QUIT TO TITLE */
    shell_input(&in, P3_BUTTON_CROSS); p3_runner_shell_step(&sh, &in);
    EXPECT_TRUE(sh.state == P3RS_TITLE);
    shell_input(&in, P3_BUTTON_START); p3_runner_shell_step(&sh, &in);
    EXPECT_TRUE(sh.state == P3RS_MENU);
    sh.menu_index = 0u;
    shell_input(&in, P3_BUTTON_CROSS); p3_runner_shell_step(&sh, &in);
    EXPECT_TRUE(sh.state == P3RS_PLAYING);
    EXPECT_TRUE(sh.mode == P3RS_MODE_ENDLESS);
    EXPECT_TRUE(sh.runner.outcome == P3_RUN_RUNNING);

    /* pause + resume via Start */
    shell_input(&in, P3_BUTTON_START); p3_runner_shell_step(&sh, &in);
    EXPECT_TRUE(sh.state == P3RS_PAUSED);
    shell_input(&in, P3_BUTTON_START); p3_runner_shell_step(&sh, &in);
    EXPECT_TRUE(sh.state == P3RS_PLAYING);

    /* run to the end with no jump -> RESULT, score recorded */
    shell_input(&in, 0u);
    for (i = 0; i < 8000 && sh.state == P3RS_PLAYING; i++) {
        p3_runner_shell_step(&sh, &in);
    }
    EXPECT_TRUE(sh.state == P3RS_RESULT);
    EXPECT_TRUE(sh.last_score == sh.runner.score);
    EXPECT_TRUE(sh.scores[sh.difficulty][0] == sh.last_score); /* first score tops the board */

    shell_input(&in, P3_BUTTON_CROSS); p3_runner_shell_step(&sh, &in);
    EXPECT_TRUE(sh.state == P3RS_MENU);

    /* every UI screen builds a valid, non-overflowing render list */
    states[0] = P3RS_TITLE; states[1] = P3RS_MENU; states[2] = P3RS_OPTIONS;
    states[3] = P3RS_SCORES; states[4] = P3RS_CREDITS;
    states[5] = P3RS_PAUSED; states[6] = P3RS_RESULT;
    for (i = 0; i < 7; i++) {
        sh.state = states[i];
        p3_runner_shell_build_render_list(&sh, &rl, 0u);
        EXPECT_TRUE(rl.overflowed == 0u);
        EXPECT_TRUE(rl.count > 0u);
    }

    /* The full credit roll exposes every selected music and SFX attribution. */
    {
        const char *required[] = {
            "MALT SHOP BOP", "KEVIN MACLEOD", "CYBER RUNNER", "ANSIMUZ",
            "SHINY TECH", "JUMP SLIDE RACE", "UMPLIX", "CC BY 4.0",
            "SOUND EFFECTS", "OOPS AND GOOD BOY", "KENNEY VLEUGELS",
            "CC0 1.0", "KENNEY.NL"
        };
        uint8_t found[sizeof(required) / sizeof(required[0])] = {0u};
        int frame;
        size_t j;
        uint32_t command;

        sh.state = P3RS_CREDITS;
        sh.credits_scroll = 0u;
        shell_input(&in, 0u);
        for (frame = 0; frame < 4000; frame++) {
            p3_runner_shell_build_render_list(&sh, &rl, 0u);
            EXPECT_TRUE(rl.overflowed == 0u);
            for (command = 0u; command < rl.count; command++) {
                if (rl.commands[command].type != P3_RENDER_TEXT) {
                    continue;
                }
                for (j = 0u; j < sizeof(required) / sizeof(required[0]); j++) {
                    if (strcmp(rl.commands[command].id, required[j]) == 0) {
                        found[j] = 1u;
                    }
                }
                EXPECT_TRUE(strcmp(rl.commands[command].id, "SOLACE") != 0);
                EXPECT_TRUE(strcmp(rl.commands[command].id, "KITTEN ON THE KEYS") != 0);
            }
            p3_runner_shell_step(&sh, &in);
        }
        for (j = 0u; j < sizeof(required) / sizeof(required[0]); j++) {
            EXPECT_TRUE(found[j] == 1u);
        }
        shell_input(&in, P3_BUTTON_CROSS);
        p3_runner_shell_step(&sh, &in);
        EXPECT_TRUE(sh.state == P3RS_MENU);
    }
}

static int render_effect_count(const P3RenderList *list, P3RenderEffectKind kind,
                               uint16_t style, uint16_t age)
{
    int count = 0;
    uint32_t i;
    for (i = 0u; i < list->count; i++) {
        const P3RenderCommand *command = &list->commands[i];
        if (command->type == P3_RENDER_EFFECT &&
            command->color == (uint16_t)kind) {
            EXPECT_TRUE(command->flags == style);
            EXPECT_TRUE(command->x == (int16_t)age);
            EXPECT_TRUE(command->y == (int16_t)P3RS_TAKEOVER_DURATION);
            count++;
        }
    }
    return count;
}

static void expect_takeover_scene_style(const P3RenderList *list,
                                        uint16_t source_style)
{
    int building_count = 0;
    int munchii_count = 0;
    int bezel_count = 0;
    uint32_t i;

    for (i = 0u; i < list->count; i++) {
        const P3RenderCommand *command = &list->commands[i];
        if (command->type == P3_RENDER_BUILDING_COLUMN) {
            EXPECT_TRUE((command->flags & P3_RENDER_BUILDING_FIDELITY_MASK) ==
                        source_style);
            building_count++;
        } else if (command->type == P3_RENDER_SPRITE) {
            EXPECT_TRUE((command->flags & P3_RENDER_SPRITE_FIDELITY_MASK) ==
                        source_style);
            if (strcmp(command->id, "munchii") == 0 ||
                strcmp(command->id, "munchii_jump") == 0) {
                munchii_count++;
            }
        } else if (command->type == P3_RENDER_BEZEL) {
            EXPECT_TRUE(command->flags == source_style);
            bezel_count++;
        }
    }

    EXPECT_TRUE(building_count > 0);
    EXPECT_TRUE(munchii_count == 1);
    EXPECT_TRUE(bezel_count == (source_style < 3u ? 1 : 0));
}

static void shell_place_hit(P3RunnerShell *sh, uint8_t fidelity, int practice)
{
    P3RunObstacle *obstacle;
    p3_runner_init_level1(&sh->runner, P3_RUN_STANDARD);
    sh->state = P3RS_PLAYING;
    sh->runner.practice = (uint8_t)(practice != 0);
    sh->runner.fidelity = fidelity;
    sh->runner.invuln = 0u;
    sh->runner.course.obstacle_count = 1u;
    obstacle = &sh->runner.course.obstacles[0];
    obstacle->x = sh->runner.player.x - p3_fixed_from_int(32);
    obstacle->y = sh->runner.player.y - p3_fixed_from_int(32);
    obstacle->w = 96;
    obstacle->h = 96;
}

static void shell_place_heal(P3RunnerShell *sh, uint8_t fidelity, int practice)
{
    P3RunTreat *treat;
    p3_runner_init_level1(&sh->runner, P3_RUN_STANDARD);
    sh->state = P3RS_PLAYING;
    sh->runner.practice = (uint8_t)(practice != 0);
    sh->runner.fidelity = fidelity;
    sh->runner.course.obstacle_count = 0u;
    sh->runner.course.treat_count = 1u;
    treat = &sh->runner.course.treats[0];
    treat->x = sh->runner.player.x - p3_fixed_from_int(32);
    treat->y = sh->runner.player.y - p3_fixed_from_int(32);
    treat->w = 96;
    treat->h = 96;
    treat->taken = 0u;
}

static void test_shell_takeovers(void)
{
    static const char *const oops_ids[P3_RUN_MAX_FIDELITY] = {
        P3_AUDIO_SFX_OOPS_1950S,
        P3_AUDIO_SFX_OOPS_1980S,
        P3_AUDIO_SFX_OOPS_2000S,
        P3_AUDIO_SFX_OOPS_MODERN,
    };
    static const char *const good_boy_ids[P3_RUN_MAX_FIDELITY] = {
        P3_AUDIO_SFX_GOOD_BOY_1950S,
        P3_AUDIO_SFX_GOOD_BOY_1980S,
        P3_AUDIO_SFX_GOOD_BOY_2000S,
        P3_AUDIO_SFX_GOOD_BOY_MODERN,
    };
    P3RunnerShell sh;
    P3Input in;
    P3RenderList render;
    uint32_t frozen_hash;
    uint32_t first_render_hash;
    int age;
    uint8_t source_fidelity;

    p3_runner_shell_init(&sh);
    shell_input(&in, 0u);

    /* The list is an edge-only result of the latest shell tick. Even if a
     * caller leaves old data in it, idle and paused ticks clear it first. */
    (void)p3_audio_push_sfx(&sh.audio, P3_AUDIO_SFX_OOPS_MODERN, 255u, 64);
    p3_runner_shell_step(&sh, &in);
    expect_shell_sfx_empty(&sh);
    sh.state = P3RS_PAUSED;
    (void)p3_audio_push_sfx(&sh.audio, P3_AUDIO_SFX_GOOD_BOY_MODERN, 255u, -64);
    p3_runner_shell_step(&sh, &in);
    expect_shell_sfx_empty(&sh);

    p3_runner_shell_init(&sh);
    shell_place_hit(&sh, 4u, 1);
    p3_runner_shell_step(&sh, &in);
    EXPECT_TRUE(sh.runner.fidelity == 3u);
    EXPECT_TRUE(sh.takeover_kind == P3_RENDER_EFFECT_OOPS);
    EXPECT_TRUE(sh.takeover_style == 3u); /* source tier: modern */
    expect_shell_sfx(&sh, P3_AUDIO_SFX_OOPS_MODERN);
    frozen_hash = p3_runner_state_hash(&sh.runner);
    first_render_hash = 0u;
    for (age = 0; age < (int)P3RS_TAKEOVER_DURATION; age++) {
        p3_runner_shell_build_render_list(&sh, &render, 0u);
        EXPECT_TRUE(render_effect_count(&render, P3_RENDER_EFFECT_OOPS, 3u,
                                        (uint16_t)age) == 1);
        expect_munchii_outline(
            &render, P3_RENDER_SPRITE_MUNCHII_OUTLINE_WHITE
        );
        if (age == 0) {
            first_render_hash = p3_render_list_hash(&render);
        } else if (age == 1) {
            EXPECT_TRUE(p3_render_list_hash(&render) != first_render_hash);
        }
        EXPECT_TRUE(p3_runner_state_hash(&sh.runner) == frozen_hash);
        if (age == 0) {
            shell_input(&in, P3_BUTTON_R1);
        }
        p3_runner_shell_step(&sh, &in);
        expect_shell_sfx_empty(&sh);
        if (age == 0) {
            EXPECT_TRUE(sh.munchii_outline_enabled == 0u);
            shell_input(&in, 0u);
        }
    }
    EXPECT_TRUE(sh.takeover_kind == P3_RENDER_EFFECT_NONE);
    EXPECT_TRUE(p3_runner_state_hash(&sh.runner) != frozen_hash);
    EXPECT_TRUE(sh.runner.invuln == P3_RUN_HIT_GRACE - 1u);

    /* White replaces the old i-frame blink: every animation field contains
     * exactly one visible Munchii command while grace is active. */
    for (age = 0; age < 32; age++) {
        p3_runner_shell_build_render_list(&sh, &render, (uint32_t)age);
        expect_munchii_outline(
            &render, P3_RENDER_SPRITE_MUNCHII_OUTLINE_WHITE
        );
    }
    sh.runner.course.obstacle_count = 0u;
    for (age = 0; age < (int)P3_RUN_HIT_GRACE && sh.runner.invuln > 1u;
         age++) {
        p3_runner_shell_step(&sh, &in);
    }
    EXPECT_TRUE(sh.runner.invuln == 1u);
    p3_runner_shell_build_render_list(&sh, &render, 0u);
    expect_munchii_outline(
        &render, P3_RENDER_SPRITE_MUNCHII_OUTLINE_WHITE
    );
    p3_runner_shell_step(&sh, &in);
    EXPECT_TRUE(sh.runner.invuln == 0u);
    p3_runner_shell_build_render_list(&sh, &render, 0u);
    expect_munchii_outline(
        &render, P3_RENDER_SPRITE_MUNCHII_OUTLINE_NONE
    );

    /* Power-ups and power-downs both use the source/current era, never the
     * fidelity reached after the event. Cover every nonterminal mapping. */
    for (source_fidelity = 1u; source_fidelity < P3_RUN_MAX_FIDELITY;
         source_fidelity++) {
        p3_runner_shell_init(&sh);
        shell_place_heal(&sh, source_fidelity, 1);
        p3_runner_shell_step(&sh, &in);
        EXPECT_TRUE(sh.runner.fidelity == source_fidelity + 1u);
        EXPECT_TRUE(sh.takeover_kind == P3_RENDER_EFFECT_GOOD_BOY);
        EXPECT_TRUE(sh.takeover_style == source_fidelity - 1u);
        expect_shell_sfx(&sh, good_boy_ids[source_fidelity - 1u]);
        p3_runner_shell_build_render_list(&sh, &render, 0u);
        EXPECT_TRUE(render_effect_count(
            &render, P3_RENDER_EFFECT_GOOD_BOY,
            (uint16_t)(source_fidelity - 1u), 0u) == 1);
        expect_munchii_outline(
            &render, P3_RENDER_SPRITE_MUNCHII_OUTLINE_RAINBOW
        );
    }
    for (source_fidelity = 2u; source_fidelity <= P3_RUN_MAX_FIDELITY;
         source_fidelity++) {
        p3_runner_shell_init(&sh);
        shell_place_hit(&sh, source_fidelity, 1);
        p3_runner_shell_step(&sh, &in);
        EXPECT_TRUE(sh.runner.fidelity == source_fidelity - 1u);
        EXPECT_TRUE(sh.takeover_kind == P3_RENDER_EFFECT_OOPS);
        EXPECT_TRUE(sh.takeover_style == source_fidelity - 1u);
        expect_shell_sfx(&sh, oops_ids[source_fidelity - 1u]);
        p3_runner_shell_build_render_list(&sh, &render, 0u);
        EXPECT_TRUE(render_effect_count(
            &render, P3_RENDER_EFFECT_OOPS,
            (uint16_t)(source_fidelity - 1u), 0u) == 1);
        expect_munchii_outline(
            &render, P3_RENDER_SPRITE_MUNCHII_OUTLINE_WHITE
        );
    }

    /* Rainbow is driven by takeover age, not the frozen renderer animation
     * clock, and overrides any remaining white hit grace. */
    p3_runner_shell_init(&sh);
    shell_place_heal(&sh, 2u, 1);
    sh.runner.invuln = 10u;
    p3_runner_shell_step(&sh, &in);
    EXPECT_TRUE(sh.takeover_kind == P3_RENDER_EFFECT_GOOD_BOY);
    expect_shell_sfx(&sh, P3_AUDIO_SFX_GOOD_BOY_1980S);
    for (age = 0; age < (int)P3RS_TAKEOVER_DURATION; age++) {
        uint16_t flags;
        uint16_t expected_phase = (uint16_t)(((uint16_t)age >> 1u) & 7u);
        p3_runner_shell_build_render_list(&sh, &render, 77u);
        flags = expect_munchii_outline(
            &render, P3_RENDER_SPRITE_MUNCHII_OUTLINE_RAINBOW
        );
        EXPECT_TRUE((flags & P3_RENDER_SPRITE_MUNCHII_OUTLINE_PHASE_MASK) ==
                    (uint16_t)(expected_phase <<
                        P3_RENDER_SPRITE_MUNCHII_OUTLINE_PHASE_SHIFT));
        p3_runner_shell_step(&sh, &in);
        expect_shell_sfx_empty(&sh);
    }
    EXPECT_TRUE(sh.takeover_kind == P3_RENDER_EFFECT_NONE);
    EXPECT_TRUE(sh.runner.invuln == P3RS_RAINBOW_OUTLINE_TAIL);
    EXPECT_TRUE(sh.rainbow_outline_ticks == P3RS_RAINBOW_OUTLINE_TAIL);

    /* The card clears into ten active seconds of rainbow, continuing at the
     * next logical phase. It overrides residual hit grace and the manual white
     * toggle, but freezes while paused. */
    sh.runner.course.obstacle_count = 1u;
    sh.runner.course.treat_count = 0u;
    sh.runner.course.bird_count = 0u;
    sh.runner.course.obstacles[0].x =
        sh.runner.player.x - p3_fixed_from_int(32);
    sh.runner.course.obstacles[0].y =
        sh.runner.player.y - p3_fixed_from_int(32);
    sh.runner.course.obstacles[0].w = 96;
    sh.runner.course.obstacles[0].h = 96;
    sh.munchii_outline_enabled = 1u;
    p3_runner_shell_build_render_list(&sh, &render, 77u);
    {
        uint16_t flags = expect_munchii_outline(
            &render, P3_RENDER_SPRITE_MUNCHII_OUTLINE_RAINBOW
        );
        uint16_t expected_phase = (uint16_t)(
            (P3RS_TAKEOVER_DURATION >> 1u) & 7u
        );
        EXPECT_TRUE((flags & P3_RENDER_SPRITE_MUNCHII_OUTLINE_PHASE_MASK) ==
                    (uint16_t)(expected_phase <<
                        P3_RENDER_SPRITE_MUNCHII_OUTLINE_PHASE_SHIFT));
    }
    sh.munchii_outline_enabled = 0u;
    shell_input(&in, P3_BUTTON_START);
    p3_runner_shell_step(&sh, &in);
    EXPECT_TRUE(sh.state == P3RS_PAUSED);
    EXPECT_TRUE(sh.rainbow_outline_ticks == P3RS_RAINBOW_OUTLINE_TAIL);
    EXPECT_TRUE(sh.runner.invuln == P3RS_RAINBOW_OUTLINE_TAIL);
    shell_input(&in, 0u);
    for (age = 0; age < 120; age++) {
        p3_runner_shell_step(&sh, &in);
    }
    EXPECT_TRUE(sh.rainbow_outline_ticks == P3RS_RAINBOW_OUTLINE_TAIL);
    EXPECT_TRUE(sh.runner.invuln == P3RS_RAINBOW_OUTLINE_TAIL);
    p3_runner_shell_build_render_list(&sh, &render, 77u);
    expect_munchii_outline(
        &render, P3_RENDER_SPRITE_MUNCHII_OUTLINE_RAINBOW
    );
    shell_input(&in, P3_BUTTON_START);
    p3_runner_shell_step(&sh, &in);
    EXPECT_TRUE(sh.state == P3RS_PLAYING);
    EXPECT_TRUE(sh.rainbow_outline_ticks == P3RS_RAINBOW_OUTLINE_TAIL);
    EXPECT_TRUE(sh.runner.invuln == P3RS_RAINBOW_OUTLINE_TAIL);
    shell_input(&in, 0u);

    for (age = 0; age < (int)P3RS_RAINBOW_OUTLINE_TAIL; age++) {
        uint16_t flags;
        uint8_t protected_fidelity = sh.runner.fidelity;
        uint16_t expected_phase = (uint16_t)(
            ((P3RS_TAKEOVER_DURATION + (uint16_t)age) >> 1u) & 7u
        );
        EXPECT_TRUE(sh.rainbow_outline_ticks ==
                    (uint16_t)(P3RS_RAINBOW_OUTLINE_TAIL - age));
        EXPECT_TRUE(sh.runner.invuln == sh.rainbow_outline_ticks);
        EXPECT_TRUE(sh.takeover_kind == P3_RENDER_EFFECT_NONE);
        p3_runner_shell_build_render_list(&sh, &render, 77u);
        flags = expect_munchii_outline(
            &render, P3_RENDER_SPRITE_MUNCHII_OUTLINE_RAINBOW
        );
        EXPECT_TRUE((flags & P3_RENDER_SPRITE_MUNCHII_OUTLINE_PHASE_MASK) ==
                    (uint16_t)(expected_phase <<
                        P3_RENDER_SPRITE_MUNCHII_OUTLINE_PHASE_SHIFT));
        sh.runner.course.obstacles[0].x =
            sh.runner.player.x - p3_fixed_from_int(32);
        sh.runner.course.obstacles[0].y =
            sh.runner.player.y - p3_fixed_from_int(32);
        p3_runner_shell_step(&sh, &in);
        if (age + 1 < (int)P3RS_RAINBOW_OUTLINE_TAIL) {
            EXPECT_TRUE(sh.runner.fidelity == protected_fidelity);
            EXPECT_TRUE(sh.runner.event_hit == 0u);
            EXPECT_TRUE(sh.takeover_kind == P3_RENDER_EFFECT_NONE);
        }
    }
    EXPECT_TRUE(sh.rainbow_outline_ticks == 0u);
    EXPECT_TRUE(sh.runner.invuln == P3_RUN_HIT_GRACE);
    EXPECT_TRUE(sh.runner.event_hit == 1u);
    EXPECT_TRUE(sh.runner.fidelity == 2u);
    EXPECT_TRUE(sh.takeover_kind == P3_RENDER_EFFECT_OOPS);
    expect_shell_sfx(&sh, P3_AUDIO_SFX_OOPS_2000S);
    p3_runner_shell_build_render_list(&sh, &render, 77u);
    expect_munchii_outline(
        &render, P3_RENDER_SPRITE_MUNCHII_OUTLINE_WHITE
    );

    /* Restarting a run clears any unfinished rainbow reward and protection. */
    p3_runner_shell_init(&sh);
    shell_place_heal(&sh, 2u, 1);
    p3_runner_shell_step(&sh, &in);
    EXPECT_TRUE(sh.rainbow_outline_ticks == P3RS_RAINBOW_OUTLINE_TAIL);
    sh.takeover_kind = P3_RENDER_EFFECT_NONE;
    sh.rainbow_outline_ticks = 42u;
    sh.state = P3RS_PAUSED;
    sh.pause_index = 1u;
    shell_input(&in, P3_BUTTON_CROSS);
    p3_runner_shell_step(&sh, &in);
    EXPECT_TRUE(sh.state == P3RS_PLAYING);
    EXPECT_TRUE(sh.rainbow_outline_ticks == 0u);
    EXPECT_TRUE(sh.runner.invuln == 0u);
    shell_input(&in, 0u);

    /* Practice adds one clamped hit at tier 1. */
    p3_runner_shell_init(&sh);
    shell_place_hit(&sh, 1u, 1);
    p3_runner_shell_step(&sh, &in);
    EXPECT_TRUE(sh.runner.fidelity == 1u);
    EXPECT_TRUE(sh.takeover_kind == P3_RENDER_EFFECT_OOPS);
    EXPECT_TRUE(sh.takeover_style == 0u);
    expect_shell_sfx(&sh, P3_AUDIO_SFX_OOPS_1950S);
    p3_runner_shell_build_render_list(&sh, &render, 0u);
    EXPECT_TRUE(render_effect_count(
        &render, P3_RENDER_EFFECT_OOPS, 0u, 0u) == 1);
    expect_munchii_outline(
        &render, P3_RENDER_SPRITE_MUNCHII_OUTLINE_WHITE
    );

    /* A full-fidelity bone in Endless triggers the modern GOOD BOY reward even
     * though it cannot raise fidelity any further. */
    p3_runner_shell_init(&sh);
    shell_place_heal(&sh, P3_RUN_MAX_FIDELITY, 0);
    p3_runner_shell_step(&sh, &in);
    EXPECT_TRUE(sh.runner.fidelity == P3_RUN_MAX_FIDELITY);
    EXPECT_TRUE(sh.takeover_kind == P3_RENDER_EFFECT_GOOD_BOY);
    EXPECT_TRUE(sh.takeover_style == 3u);
    EXPECT_TRUE(sh.runner.invuln == P3RS_RAINBOW_OUTLINE_TAIL + 1u);
    expect_shell_sfx(&sh, P3_AUDIO_SFX_GOOD_BOY_MODERN);
    p3_runner_shell_build_render_list(&sh, &render, 0u);
    EXPECT_TRUE(render_effect_count(
        &render, P3_RENDER_EFFECT_GOOD_BOY, 3u, 0u) == 1);
    expect_munchii_outline(
        &render, P3_RENDER_SPRITE_MUNCHII_OUTLINE_RAINBOW
    );

    /* Fatal damage shows the source-tier card before recording the result. */
    p3_runner_shell_init(&sh);
    shell_place_hit(&sh, 1u, 0);
    p3_runner_shell_step(&sh, &in);
    EXPECT_TRUE(sh.runner.outcome == P3_RUN_DOWNED);
    EXPECT_TRUE(sh.state == P3RS_PLAYING);
    EXPECT_TRUE(sh.takeover_kind == P3_RENDER_EFFECT_OOPS);
    EXPECT_TRUE(sh.takeover_style == 0u);
    expect_shell_sfx(&sh, P3_AUDIO_SFX_OOPS_1950S);
    sh.munchii_outline_enabled = 1u;
    for (age = 0; age < (int)P3RS_TAKEOVER_DURATION; age++) {
        p3_runner_shell_build_render_list(&sh, &render, 0u);
        EXPECT_TRUE(render_effect_count(&render, P3_RENDER_EFFECT_OOPS, 0u,
                                        (uint16_t)age) == 1);
        expect_munchii_outline(
            &render, P3_RENDER_SPRITE_MUNCHII_OUTLINE_WHITE
        );
        p3_runner_shell_step(&sh, &in);
        expect_shell_sfx_empty(&sh);
    }
    EXPECT_TRUE(sh.state == P3RS_RESULT);
    EXPECT_TRUE(sh.last_outcome == P3_RUN_DOWNED);
    EXPECT_TRUE(sh.takeover_kind == P3_RENDER_EFFECT_NONE);
    p3_runner_shell_build_render_list(&sh, &render, 0u);
    expect_munchii_outline(
        &render, P3_RENDER_SPRITE_MUNCHII_OUTLINE_NONE
    );
}

/* Drive the authored Practice layout through the shell, including its wrap and
 * treat rearm. Each lap must emit every source-era card exactly once, in the
 * physical course order, while the frozen game scene retains that source era. */
static void test_practice_takeover_sequence(void)
{
    static const P3RenderEffectKind expected_kind[8] = {
        P3_RENDER_EFFECT_OOPS,
        P3_RENDER_EFFECT_OOPS,
        P3_RENDER_EFFECT_OOPS,
        P3_RENDER_EFFECT_OOPS,
        P3_RENDER_EFFECT_GOOD_BOY,
        P3_RENDER_EFFECT_GOOD_BOY,
        P3_RENDER_EFFECT_GOOD_BOY,
        P3_RENDER_EFFECT_GOOD_BOY
    };
    static const uint8_t expected_style[8] = {3u, 2u, 1u, 0u,
                                              0u, 1u, 2u, 3u};
    static const char *const expected_sfx[8] = {
        P3_AUDIO_SFX_OOPS_MODERN,
        P3_AUDIO_SFX_OOPS_2000S,
        P3_AUDIO_SFX_OOPS_1980S,
        P3_AUDIO_SFX_OOPS_1950S,
        P3_AUDIO_SFX_GOOD_BOY_1950S,
        P3_AUDIO_SFX_GOOD_BOY_1980S,
        P3_AUDIO_SFX_GOOD_BOY_2000S,
        P3_AUDIO_SFX_GOOD_BOY_MODERN,
    };
    P3RunnerShell sh;
    P3Input in;
    P3RenderList render;
    uint8_t seen[2][2][P3_RUN_MAX_FIDELITY] = {{{0u}}};
    int event_count = 0;
    int field;

    p3_runner_shell_init(&sh);
    sh.state = P3RS_MENU;
    sh.menu_index = 1u;
    shell_input(&in, P3_BUTTON_CROSS);
    p3_runner_shell_step(&sh, &in);
    EXPECT_TRUE(sh.state == P3RS_PLAYING);
    EXPECT_TRUE(sh.mode == P3RS_MODE_PRACTICE);
    EXPECT_TRUE(sh.runner.course.obstacle_count == 4u);
    EXPECT_TRUE(sh.runner.course.treat_count == 4u);

    shell_input(&in, 0u);
    for (field = 0; field < 12000 && event_count < 16; field++) {
        int lap;
        int slot;
        int kind_index;

        p3_runner_shell_step(&sh, &in);
        if (sh.takeover_kind == P3_RENDER_EFFECT_NONE ||
            sh.takeover_age != 0u) {
            expect_shell_sfx_empty(&sh);
            continue;
        }

        lap = event_count / 8;
        slot = event_count % 8;
        kind_index = expected_kind[slot] == P3_RENDER_EFFECT_OOPS ? 0 : 1;
        EXPECT_TRUE(sh.takeover_kind == (uint8_t)expected_kind[slot]);
        EXPECT_TRUE(sh.takeover_style == expected_style[slot]);
        expect_shell_sfx(&sh, expected_sfx[slot]);
        seen[lap][kind_index][expected_style[slot]]++;
        EXPECT_TRUE(seen[lap][kind_index][expected_style[slot]] == 1u);

        p3_runner_shell_build_render_list(&sh, &render, 4u);
        EXPECT_TRUE(render.overflowed == 0u);
        EXPECT_TRUE(render_effect_count(
            &render, expected_kind[slot], expected_style[slot], 0u) == 1);
        expect_takeover_scene_style(&render, expected_style[slot]);
        expect_munchii_outline(
            &render,
            expected_kind[slot] == P3_RENDER_EFFECT_OOPS
                ? P3_RENDER_SPRITE_MUNCHII_OUTLINE_WHITE
                : P3_RENDER_SPRITE_MUNCHII_OUTLINE_RAINBOW
        );

        /* Non-boundary pickups have already mutated runner fidelity. The render
         * assertions above therefore prove the shell restored source fidelity
         * for the frozen scene rather than accidentally using current health. */
        if (slot != 3 && slot != 7) {
            EXPECT_TRUE(sh.runner.fidelity != expected_style[slot] + 1u);
        }
        event_count++;
    }

    EXPECT_TRUE(event_count == 16);
    EXPECT_TRUE(sh.runner.loop_shift != 0);
    EXPECT_TRUE(sh.runner.fidelity == P3_RUN_MAX_FIDELITY);
    {
        int lap;
        int style;
        for (lap = 0; lap < 2; lap++) {
            for (style = 0; style < (int)P3_RUN_MAX_FIDELITY; style++) {
                EXPECT_TRUE(seen[lap][0][style] == 1u);
                EXPECT_TRUE(seen[lap][1][style] == 1u);
            }
        }
    }
}

/* High-score table keeps the top-N in descending order. */
static void test_high_scores(void)
{
    P3RunnerShell sh;
    p3_runner_shell_init(&sh);
    /* feed ascending then descending scores; table must stay sorted desc */
    {
        P3Input in;
        int i;
        uint32_t vals[7] = {100u, 500u, 50u, 900u, 300u, 700u, 10u};
        for (i = 0; i < 7; i++) {
            /* drive a run and overwrite its score to a known value, then finish */
            sh.state = P3RS_PLAYING;
            sh.difficulty = P3_RUN_STANDARD;
            p3_runner_init_level1(&sh.runner, P3_RUN_STANDARD);
            sh.runner.outcome = P3_RUN_FELL;
            sh.runner.score = vals[i];
            shell_input(&in, 0u);
            p3_runner_shell_step(&sh, &in); /* PLAYING sees outcome!=RUNNING -> records */
        }
    }
    {
        int i;
        for (i = 1; i < (int)P3RS_TOP_N; i++) {
            EXPECT_TRUE(sh.scores[P3_RUN_STANDARD][i - 1] >= sh.scores[P3_RUN_STANDARD][i]);
        }
        EXPECT_TRUE(sh.scores[P3_RUN_STANDARD][0] == 900u); /* highest on top */
    }
}

/* A zero seed is valid (rng avoids the all-zero state). */
static void test_zero_seed(void)
{
    P3Runner r;
    p3_runner_init(&r, 0u, P3_RUN_STANDARD);
    EXPECT_TRUE(r.course.width_tiles == P3_RUN_COURSE_TILES);
    EXPECT_TRUE(r.player.grounded == 1u);
    EXPECT_TRUE(r.outcome == P3_RUN_RUNNING);
}

/* The debris layer (p3_physics, the fixed-point picophysics port) must be
 * deterministic and strictly one-way: identical runs produce identical chip
 * state, and stepping debris never perturbs the runner's own state hash. */
static void test_debris_determinism_and_isolation(void)
{
    P3Runner ra, rb;
    P3Debris da, db;
    P3RunInput in;
    uint32_t hash_without_debris;
    int t;

    memset(&in, 0, sizeof(in));

    /* Baseline: runner stepped alone. */
    p3_runner_init(&ra, 77u, P3_RUN_STANDARD);
    for (t = 0; t < 600; t++) {
        in.jump_pressed = (uint8_t)((t % 47) == 0);
        in.jump_held = (uint8_t)((t % 47) < 8);
        p3_runner_step(&ra, &in);
    }
    hash_without_debris = p3_runner_state_hash(&ra);

    /* Two identical runs with debris stepped alongside. */
    p3_runner_init(&ra, 77u, P3_RUN_STANDARD);
    p3_runner_init(&rb, 77u, P3_RUN_STANDARD);
    p3_debris_reset(&da, 77u);
    p3_debris_reset(&db, 77u);
    for (t = 0; t < 600; t++) {
        in.jump_pressed = (uint8_t)((t % 47) == 0);
        in.jump_held = (uint8_t)((t % 47) < 8);
        p3_runner_step(&ra, &in);
        p3_debris_step(&da, &ra);
        p3_runner_step(&rb, &in);
        p3_debris_step(&db, &rb);
    }

    /* Determinism: identical seeds and inputs give identical debris. */
    EXPECT_TRUE(p3_phys_hash(&da.world) == p3_phys_hash(&db.world));
    /* The run actually exercised the physics: jumps landed, chips flew. */
    EXPECT_TRUE(p3_phys_hash(&da.world) != p3_phys_hash(&(P3PhysWorld){0}));
    /* Isolation: debris never feeds back into the simulation. */
    EXPECT_TRUE(p3_runner_state_hash(&ra) == hash_without_debris);
    EXPECT_TRUE(p3_runner_state_hash(&ra) == p3_runner_state_hash(&rb));

    /* Chips must never end up inside a solid tile once settled: probe every
     * live body against the course. */
    for (t = 0; t < P3_PHYS_MAX_BODIES; t++) {
        const P3PhysBody *b = &da.world.bodies[t];
        int32_t tx, ty;
        if (!b->alive) {
            continue;
        }
        tx = p3_fixed_floor(b->x) / P3_RUN_TILE;
        ty = p3_fixed_floor(b->y) / P3_RUN_TILE;
        EXPECT_TRUE(!p3_runner_is_solid(&ra.course, tx, ty));
    }
}

int main(void)
{
    test_horizontal_pace_rebalance();
    test_low_stress_course_pressure();
    test_jump_feel();
    test_coyote_grace();
    test_autorun_falls();
    test_determinism();
    test_finish_reachable();
    test_maxed_fires();
    test_fidelity_as_health();
    test_treat_heals();
    test_finish_no_softlock();
    test_post_end_is_noop();
    test_render_list();
    test_skyline_extends_below_screen();
    test_viewport_vertical_framing();
    test_building_column_render_commands();
    test_practice();
    test_practice_fidelity_boundaries();
    test_shell();
    test_shell_takeovers();
    test_practice_takeover_sequence();
    test_high_scores();
    test_zero_seed();
    test_debris_determinism_and_isolation();

    if (failures == 0) {
        printf("all runner tests passed\n");
        return 0;
    }
    fprintf(stderr, "%d runner test(s) failed\n", failures);
    return 1;
}
