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

static void set_input(P3RunInput *in, int pressed, int held, int down)
{
    in->jump_pressed = (uint8_t)pressed;
    in->jump_held = (uint8_t)held;
    in->down_held = (uint8_t)down;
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
    p3_runner_build_render_list(&r, &list, 0u, 1u);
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
        p3_runner_build_render_list(&r, &list, (uint32_t)i, 1u);
        EXPECT_TRUE(list.overflowed == 0u);
        EXPECT_TRUE(list.count <= P3_RENDER_CAPACITY);
    }
}

/* The practice area: flat (no falls), 3 power-downs then 3 power-ups, non-lethal,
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
    EXPECT_TRUE(r.course.obstacle_count == 3u); /* 3 power-downs */
    EXPECT_TRUE(r.course.treat_count == 3u);    /* 3 power-ups */
    EXPECT_TRUE(r.course.bird_count == 0u);

    /* Flat throughout — no gaps means no falls. */
    for (c = 0; c < (int)r.course.width_tiles; c++) {
        if (r.course.roof[c] >= r.course.rows) {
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

    /* The fixed practice pace must let all 3 power-downs register (reach tier 1)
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

/* Practice emits one event per real tier transition, and nothing at either
 * clamped boundary. These event flags directly drive fidelity-dependent FX. */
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
    EXPECT_TRUE(damage_count == 3);
    EXPECT_TRUE(damage_tiers[0] == 3u);
    EXPECT_TRUE(damage_tiers[1] == 2u);
    EXPECT_TRUE(damage_tiers[2] == 1u);
    EXPECT_TRUE(heal_count == 3);
    EXPECT_TRUE(heal_tiers[0] == 2u);
    EXPECT_TRUE(heal_tiers[1] == 3u);
    EXPECT_TRUE(heal_tiers[2] == 4u);

    /* A practice hazard touching tier 1 cannot change fidelity. */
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
    EXPECT_TRUE(r.event_hit == 0u);
    EXPECT_TRUE(r.invuln == 0u);

    /* A treat touching tier 4 is consumed and still wins collision priority,
     * but it is not a heal transition. */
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
    EXPECT_TRUE(r.event_heal == 0u);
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

static void test_shell(void)
{
    P3RunnerShell sh;
    P3Input in;
    P3RenderList rl;
    P3RunDifficulty d0;
    int i;
    int found_munchii;
    uint8_t states[7];

    p3_runner_shell_init(&sh);
    EXPECT_TRUE(sh.state == P3RS_TITLE);
    EXPECT_TRUE(sh.munchii_outline_enabled == 1u);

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
    found_munchii = 0;
    p3_runner_shell_build_render_list(&sh, &rl, 1u);
    for (i = 0; i < (int)rl.count; i++) {
        if (rl.commands[i].type == P3_RENDER_SPRITE &&
            (strcmp(rl.commands[i].id, "munchii") == 0 ||
             strcmp(rl.commands[i].id, "munchii_jump") == 0)) {
            found_munchii = 1;
            EXPECT_TRUE((rl.commands[i].flags & P3_RENDER_SPRITE_MUNCHII_OUTLINE) != 0u);
        }
    }
    EXPECT_TRUE(found_munchii);

    /* R1 toggles the cosmetic outline without leaving or restarting play. */
    shell_input(&in, P3_BUTTON_R1); p3_runner_shell_step(&sh, &in);
    EXPECT_TRUE(sh.state == P3RS_PLAYING);
    EXPECT_TRUE(sh.munchii_outline_enabled == 0u);
    found_munchii = 0;
    p3_runner_shell_build_render_list(&sh, &rl, 1u);
    for (i = 0; i < (int)rl.count; i++) {
        if (rl.commands[i].type == P3_RENDER_SPRITE &&
            (strcmp(rl.commands[i].id, "munchii") == 0 ||
             strcmp(rl.commands[i].id, "munchii_jump") == 0)) {
            found_munchii = 1;
            EXPECT_TRUE((rl.commands[i].flags & P3_RENDER_SPRITE_MUNCHII_OUTLINE) == 0u);
        }
    }
    EXPECT_TRUE(found_munchii);
    shell_input(&in, P3_BUTTON_R1); p3_runner_shell_step(&sh, &in);
    EXPECT_TRUE(sh.munchii_outline_enabled == 1u);

    /* pause -> quit to title, then PLAY (index 0) an endless run */
    shell_input(&in, P3_BUTTON_START); p3_runner_shell_step(&sh, &in); /* pause */
    EXPECT_TRUE(sh.state == P3RS_PAUSED);
    shell_input(&in, P3_BUTTON_R1); p3_runner_shell_step(&sh, &in);
    EXPECT_TRUE(sh.state == P3RS_PAUSED);
    EXPECT_TRUE(sh.munchii_outline_enabled == 0u);
    shell_input(&in, P3_BUTTON_R1); p3_runner_shell_step(&sh, &in);
    EXPECT_TRUE(sh.munchii_outline_enabled == 1u);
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

    /* The full music credit roll exposes all selected titles and artists. */
    {
        const char *required[] = {
            "MALT SHOP BOP", "KEVIN MACLEOD", "CYBER RUNNER", "ANSIMUZ",
            "SHINY TECH", "JUMP SLIDE RACE", "UMPLIX", "CC BY 4.0"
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

int main(void)
{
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
    test_practice();
    test_practice_fidelity_boundaries();
    test_shell();
    test_high_scores();
    test_zero_seed();

    if (failures == 0) {
        printf("all runner tests passed\n");
        return 0;
    }
    fprintf(stderr, "%d runner test(s) failed\n", failures);
    return 1;
}
