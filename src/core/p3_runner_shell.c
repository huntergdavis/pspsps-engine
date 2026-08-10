#include "p3_runner_shell.h"
#include "p3_runner_render.h"

#include <stdio.h>
#include <string.h>

#define RGB15(r, g, b) \
    ((uint16_t)(((uint16_t)(r) >> 3) | (((uint16_t)(g) >> 3) << 5) | (((uint16_t)(b) >> 3) << 10)))

#define SCREEN_W 320
#define SCREEN_H 240
#define TEXT_ADVANCE 8   /* matches the PS1 renderer's text advance */
#define TAKEOVER_SFX_VOLUME P3_AUDIO_VOLUME_MAX

/* Credits roll. One editable table; emphasis picks the colour (2=title,
 * 1=accent, 0=dim), blank strings are spacers. */
#define CREDITS_LINE_H 18
#define CREDITS_SPEED 2   /* frames per pixel scrolled (~30 px/s at 60Hz) */

static const struct { const char *t; uint8_t emph; } CREDITS[] = {
    { "ZOOMIES", 2 },
    { "A ROOFTOP RUNNER", 1 },
    { "", 0 },
    { "A GAME BY", 0 },
    { "HUNTER DAVIS", 2 },
    { "", 0 },
    { "", 0 },
    { "BUILT WITH", 0 },
    { "PSN00BSDK", 1 },
    { "MKPSXISO", 1 },
    { "", 0 },
    { "", 0 },
    { "DEBRIS PHYSICS", 0 },
    { "PICOPHYSICS", 1 },
    { "KAZADE", 0 },
    { "CC0 PUBLIC DOMAIN", 0 },
    { "GITLAB.COM SLASH KAZADE", 0 },
    { "", 0 },
    { "", 0 },
    { "MUSIC", 0 },
    { "FEATURED MUSIC", 1 },
    { "", 0 },
    { "LEVEL 1", 0 },
    { "MALT SHOP BOP", 1 },
    { "KEVIN MACLEOD", 0 },
    { "CC BY 4.0", 0 },
    { "INCOMPETECH.COM", 0 },
    { "", 0 },
    { "LEVEL 2", 0 },
    { "CYBER RUNNER", 1 },
    { "ANSIMUZ", 0 },
    { "CC0 1.0", 0 },
    { "OPENGAMEART.ORG", 0 },
    { "", 0 },
    { "LEVEL 3", 0 },
    { "SHINY TECH", 1 },
    { "KEVIN MACLEOD", 0 },
    { "CC BY 4.0", 0 },
    { "INCOMPETECH.COM", 0 },
    { "", 0 },
    { "LEVEL 4", 0 },
    { "JUMP SLIDE RACE", 1 },
    { "UMPLIX", 0 },
    { "CC BY 4.0", 0 },
    { "OPENGAMEART.ORG", 0 },
    { "", 0 },
    { "ADAPTED FOR PS1 XA", 0 },
    { "FULL LINKS IN MUSIC CREDITS", 0 },
    { "", 0 },
    { "", 0 },
    { "SOUND EFFECTS", 0 },
    { "OOPS AND GOOD BOY", 1 },
    { "KENNEY VLEUGELS", 0 },
    { "CC0 1.0", 0 },
    { "KENNEY.NL", 0 },
    { "", 0 },
    { "", 0 },
    { "THANKS FOR PLAYING", 2 },
};
#define CREDITS_COUNT ((int)(sizeof(CREDITS) / sizeof(CREDITS[0])))
#define CREDITS_ROLL_PX (CREDITS_COUNT * CREDITS_LINE_H + SCREEN_H)

#define COL_TITLE   RGB15(232, 232, 255)
#define COL_DIM     RGB15(140, 140, 160)
#define COL_SEL     RGB15(255, 232, 120)
#define COL_ACCENT  RGB15(120, 240, 140)
#define COL_BG      RGB15(10, 10, 24)
#define COL_PANEL   RGB15(24, 24, 44)

static int pressed(const P3Input *in, uint32_t btn)
{
    return (in->pressed & btn) != 0u;
}

const char *p3_runner_difficulty_name(P3RunDifficulty d)
{
    switch (d) {
    case P3_RUN_CRUISE: return "CRUISE";
    case P3_RUN_FRANTIC: return "FRANTIC";
    default: return "STANDARD";
    }
}

const char *p3_runner_mode_name(P3RunnerMode m)
{
    return (m == P3RS_MODE_PRACTICE) ? "PRACTICE" : "ENDLESS";
}

/* ---- helpers ---- */

static void menu_nav(uint8_t *idx, int count, const P3Input *in)
{
    if (pressed(in, P3_BUTTON_UP)) {
        *idx = (uint8_t)((*idx + count - 1) % count);
    }
    if (pressed(in, P3_BUTTON_DOWN)) {
        *idx = (uint8_t)((*idx + 1) % count);
    }
}

/* Insert a score into the descending top-N table for a difficulty; return the
 * 0-based rank achieved, or -1 if it didn't place. */
static int insert_score(P3RunnerShell *s, P3RunDifficulty d, uint32_t score)
{
    uint32_t *tbl = s->scores[d];
    int i;
    int j;

    for (i = 0; i < (int)P3RS_TOP_N; i++) {
        if (score > tbl[i]) {
            for (j = (int)P3RS_TOP_N - 1; j > i; j--) {
                tbl[j] = tbl[j - 1];
            }
            tbl[i] = score;
            return i;
        }
    }
    return -1;
}

static void start_run(P3RunnerShell *s)
{
    s->rainbow_outline_ticks = 0u;
    s->takeover_kind = P3_RENDER_EFFECT_NONE;
    s->takeover_age = 0u;
    s->takeover_style = 0u;
    if (s->mode == P3RS_MODE_PRACTICE) {
        p3_runner_init_level1(&s->runner, s->difficulty); /* seamless looping area */
    } else {
        s->seed++;
        p3_runner_init(&s->runner, s->seed, s->difficulty);
    }
    p3_debris_reset(&s->debris, s->seed);
}

static void finish_run(P3RunnerShell *s)
{
    s->last_score = s->runner.score;
    s->last_outcome = s->runner.outcome;
    s->last_rank = (int8_t)insert_score(s, s->difficulty, s->runner.score);
    s->state = P3RS_RESULT;
}

static void begin_takeover(P3RunnerShell *s, P3RenderEffectKind kind, uint8_t fidelity)
{
    if (fidelity < 1u) {
        fidelity = 1u;
    } else if (fidelity > P3_RUN_MAX_FIDELITY) {
        fidelity = P3_RUN_MAX_FIDELITY;
    }
    s->takeover_kind = (uint8_t)kind;
    s->takeover_age = 0u;
    s->takeover_style = (uint8_t)(fidelity - 1u);
    if (kind == P3_RENDER_EFFECT_GOOD_BOY) {
        uint16_t reward_invuln = (uint16_t)(
            P3RS_RAINBOW_OUTLINE_TAIL + 1u
        );
        s->rainbow_outline_ticks = P3RS_RAINBOW_OUTLINE_TAIL;
        /* The takeover-exit field steps the runner before the rainbow tail
         * starts decrementing. Seed one extra tick so both timers become 600
         * together, then expire on the same first non-rainbow gameplay field. */
        if (s->runner.invuln < reward_invuln) {
            s->runner.invuln = reward_invuln;
        }
    } else if (kind == P3_RENDER_EFFECT_OOPS) {
        s->rainbow_outline_ticks = 0u;
    }
}

static const char *takeover_sfx_id(P3RenderEffectKind kind, uint8_t fidelity)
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

    if (fidelity < 1u) {
        fidelity = 1u;
    } else if (fidelity > P3_RUN_MAX_FIDELITY) {
        fidelity = P3_RUN_MAX_FIDELITY;
    }
    return kind == P3_RENDER_EFFECT_OOPS
        ? oops_ids[fidelity - 1u]
        : good_boy_ids[fidelity - 1u];
}

static void emit_takeover_sfx(P3RunnerShell *s,
                              P3RenderEffectKind kind,
                              uint8_t fidelity)
{
    (void)p3_audio_push_sfx(
        &s->audio, takeover_sfx_id(kind, fidelity), TAKEOVER_SFX_VOLUME, 0
    );
}

static uint16_t munchii_outline_flags(const P3RunnerShell *s)
{
    if (s->state == P3RS_PLAYING &&
            s->takeover_kind == P3_RENDER_EFFECT_GOOD_BOY) {
        uint16_t phase = (uint16_t)((s->takeover_age >> 1u) & 7u);
        return (uint16_t)(P3_RENDER_SPRITE_MUNCHII_OUTLINE_RAINBOW |
                          (phase <<
                           P3_RENDER_SPRITE_MUNCHII_OUTLINE_PHASE_SHIFT));
    }
    if (s->state == P3RS_PLAYING &&
            s->takeover_kind == P3_RENDER_EFFECT_OOPS) {
        return P3_RENDER_SPRITE_MUNCHII_OUTLINE_WHITE;
    }
    if ((s->state == P3RS_PLAYING || s->state == P3RS_PAUSED) &&
            s->runner.outcome == P3_RUN_RUNNING &&
            s->rainbow_outline_ticks > 0u) {
        uint16_t elapsed = (uint16_t)(
            P3RS_TAKEOVER_DURATION +
            (P3RS_RAINBOW_OUTLINE_TAIL - s->rainbow_outline_ticks)
        );
        uint16_t phase = (uint16_t)((elapsed >> 1u) & 7u);
        return (uint16_t)(P3_RENDER_SPRITE_MUNCHII_OUTLINE_RAINBOW |
                          (phase <<
                           P3_RENDER_SPRITE_MUNCHII_OUTLINE_PHASE_SHIFT));
    }
    if ((s->state == P3RS_PLAYING || s->state == P3RS_PAUSED) &&
            s->runner.outcome == P3_RUN_RUNNING && s->runner.invuln > 0u) {
        return P3_RENDER_SPRITE_MUNCHII_OUTLINE_WHITE;
    }
    if ((s->state == P3RS_PLAYING || s->state == P3RS_PAUSED) &&
            s->munchii_outline_enabled != 0u) {
        return P3_RENDER_SPRITE_MUNCHII_OUTLINE_WHITE;
    }
    return P3_RENDER_SPRITE_MUNCHII_OUTLINE_NONE;
}

/* ---- lifecycle ---- */

void p3_runner_shell_init(P3RunnerShell *s)
{
    memset(s, 0, sizeof(*s));
    s->state = P3RS_TITLE;
    s->difficulty = P3_RUN_CRUISE;
    s->mode = P3RS_MODE_ENDLESS;
    s->seed = 1u;
    s->last_rank = -1;
    s->munchii_outline_enabled = 0u;
}

void p3_runner_shell_step(P3RunnerShell *s, const P3Input *input)
{
    p3_audio_list_init(&s->audio);
    s->frame++;

    switch (s->state) {
    case P3RS_TITLE:
        if (pressed(input, P3_BUTTON_START) || pressed(input, P3_BUTTON_CROSS)) {
            s->state = P3RS_MENU;
            s->menu_index = 0u;
        }
        break;

    case P3RS_MENU: {
        /* Dispatch confirm against the item highlighted at the START of the
         * frame, not the post-nav index: a same-frame D-pad+Cross edge (the
         * analog stick ORs into the D-pad) must not confirm the wrong item. */
        uint8_t idx = s->menu_index;
        menu_nav(&s->menu_index, 5, input);
        if (pressed(input, P3_BUTTON_CROSS)) {
            if (idx == 0u) {
                s->mode = P3RS_MODE_ENDLESS;
                start_run(s);
                s->state = P3RS_PLAYING;
            } else if (idx == 1u) {
                s->mode = P3RS_MODE_PRACTICE;
                start_run(s);
                s->state = P3RS_PLAYING;
            } else if (idx == 2u) {
                s->state = P3RS_OPTIONS;
                s->options_index = 0u;
            } else if (idx == 3u) {
                s->state = P3RS_SCORES;
            } else {
                s->state = P3RS_CREDITS;
                s->credits_scroll = 0u;
            }
        } else if (pressed(input, P3_BUTTON_CIRCLE)) {
            s->state = P3RS_TITLE;
        }
        break;
    }

    case P3RS_OPTIONS: {
        uint8_t idx = s->options_index;
        menu_nav(&s->options_index, 2, input);
        if (idx == 0u) {
            if (pressed(input, P3_BUTTON_RIGHT) || pressed(input, P3_BUTTON_CROSS)) {
                s->difficulty = (P3RunDifficulty)((s->difficulty + 1) % P3_RUN_DIFFICULTY_COUNT);
            } else if (pressed(input, P3_BUTTON_LEFT)) {
                s->difficulty = (P3RunDifficulty)((s->difficulty + P3_RUN_DIFFICULTY_COUNT - 1) % P3_RUN_DIFFICULTY_COUNT);
            }
        } else if (pressed(input, P3_BUTTON_CROSS)) {
            s->state = P3RS_MENU; /* BACK */
        }
        if (pressed(input, P3_BUTTON_CIRCLE)) {
            s->state = P3RS_MENU;
        }
        break;
    }

    case P3RS_SCORES:
        if (pressed(input, P3_BUTTON_CROSS) || pressed(input, P3_BUTTON_CIRCLE)) {
            s->state = P3RS_MENU;
        }
        break;

    case P3RS_CREDITS:
        s->credits_scroll++;
        if (s->credits_scroll / CREDITS_SPEED > (uint32_t)CREDITS_ROLL_PX) {
            s->credits_scroll = 0u; /* loop the roll */
        }
        if (pressed(input, P3_BUTTON_CROSS) || pressed(input, P3_BUTTON_CIRCLE)) {
            s->state = P3RS_MENU;
        }
        break;

    case P3RS_PLAYING: {
        uint8_t takeover_was_active = (uint8_t)(
            s->takeover_kind != P3_RENDER_EFFECT_NONE
        );
        /* A takeover is true hit-stop: ignore all input and do not step any
         * runner-owned state. The shell/music/render clocks continue. Age 0 is
         * drawn on the triggering field, then the remaining ages are frozen. */
        if (s->takeover_kind != P3_RENDER_EFFECT_NONE) {
            if (s->takeover_age + 1u < P3RS_TAKEOVER_DURATION) {
                s->takeover_age++;
                break;
            }
            s->takeover_kind = P3_RENDER_EFFECT_NONE;
            s->takeover_age = 0u;
            if (s->runner.outcome != P3_RUN_RUNNING) {
                finish_run(s);
                break;
            }
        }
        if (pressed(input, P3_BUTTON_R1)) {
            s->munchii_outline_enabled ^= 1u;
        }
        if (pressed(input, P3_BUTTON_START)) {
            s->state = P3RS_PAUSED;
            s->pause_index = 0u;
            break;
        }
        {
            P3RunInput ri;
            uint8_t fidelity_before = s->runner.fidelity;
            ri.jump_pressed = (uint8_t)pressed(input, P3_BUTTON_CROSS);
            ri.jump_held = (input->held & P3_BUTTON_CROSS) != 0u ? 1u : 0u;
            ri.down_held = (input->held & P3_BUTTON_DOWN) != 0u ? 1u : 0u;
            /* Count only fields that actually advance the runner. The field
             * that exits a takeover consumes the +1 protection seed instead,
             * keeping this timer synchronized through both hit-stop and pause. */
            if (!takeover_was_active && s->rainbow_outline_ticks > 0u) {
                s->rainbow_outline_ticks--;
            }
            p3_runner_step(&s->runner, &ri);
            p3_debris_step(&s->debris, &s->runner);
            if (s->runner.event_hit != 0u) {
                /* The impact belongs to the era visible immediately before
                 * damage. This keeps all four OOPS cards reachable. */
                begin_takeover(s, P3_RENDER_EFFECT_OOPS, fidelity_before);
                emit_takeover_sfx(s, P3_RENDER_EFFECT_OOPS, fidelity_before);
            } else if (s->runner.event_heal != 0u) {
                /* Presentation art always belongs to the era visible when the
                 * event occurred, before the fidelity change is applied. */
                begin_takeover(s, P3_RENDER_EFFECT_GOOD_BOY, fidelity_before);
                emit_takeover_sfx(s, P3_RENDER_EFFECT_GOOD_BOY, fidelity_before);
            }
        }
        if (s->runner.outcome != P3_RUN_RUNNING &&
            s->takeover_kind == P3_RENDER_EFFECT_NONE) {
            finish_run(s);
        }
        break;
    }

    case P3RS_PAUSED: {
        uint8_t idx;
        if (pressed(input, P3_BUTTON_R1)) {
            s->munchii_outline_enabled ^= 1u;
        }
        if (pressed(input, P3_BUTTON_START)) {
            s->state = P3RS_PLAYING;
            break;
        }
        idx = s->pause_index;
        menu_nav(&s->pause_index, 3, input);
        if (pressed(input, P3_BUTTON_CROSS)) {
            if (idx == 0u) {
                s->state = P3RS_PLAYING;
            } else if (idx == 1u) {
                start_run(s);
                s->state = P3RS_PLAYING;
            } else {
                s->state = P3RS_TITLE;
            }
        } else if (pressed(input, P3_BUTTON_CIRCLE)) {
            s->state = P3RS_PLAYING;
        }
        break;
    }

    case P3RS_RESULT:
        if (pressed(input, P3_BUTTON_CROSS)) {
            s->state = P3RS_MENU;
            s->menu_index = 0u;
        }
        break;

    default:
        s->state = P3RS_TITLE;
        break;
    }
}

/* ---- rendering ---- */

static void text_center(P3RenderList *o, int16_t y, const char *str, uint16_t col)
{
    int n = 0;
    int16_t x;
    while (str[n] != '\0') {
        n++;
    }
    x = (int16_t)((SCREEN_W - n * TEXT_ADVANCE) / 2);
    if (x < 0) {
        x = 0;
    }
    p3_render_push_text(o, x, y, str, col);
}

static void menu_item(P3RenderList *o, int16_t y, const char *label, int selected)
{
    char buf[40];
    snprintf(buf, sizeof(buf), "%s%s", selected ? "> " : "  ", label);
    text_center(o, y, buf, selected ? COL_SEL : COL_DIM);
}

static void draw_title(const P3RunnerShell *s, P3RenderList *o)
{
    char line[32];
    text_center(o, 44, "ZOOMIES", COL_TITLE);
    text_center(o, 72, "A ROOFTOP RUNNER", COL_DIM);
    if ((s->frame / 20u) % 2u == 0u) {
        text_center(o, 150, "PRESS START", COL_ACCENT);
    }
    snprintf(line, sizeof(line), "BEST %06u", (unsigned)s->scores[s->difficulty][0]);
    text_center(o, 196, line, COL_DIM);
}

static void draw_menu(const P3RunnerShell *s, P3RenderList *o)
{
    text_center(o, 36, "ZOOMIES", COL_TITLE);
    menu_item(o, 96, "PLAY", s->menu_index == 0u);
    menu_item(o, 118, "PRACTICE", s->menu_index == 1u);
    menu_item(o, 140, "OPTIONS", s->menu_index == 2u);
    menu_item(o, 162, "HIGH SCORES", s->menu_index == 3u);
    menu_item(o, 184, "CREDITS", s->menu_index == 4u);
}

static void draw_credits(const P3RunnerShell *s, P3RenderList *o)
{
    const int16_t foot_y = 210;   /* top of the pinned footer band */
    int p = (int)(s->credits_scroll / CREDITS_SPEED);
    int i;

    /* Solid footer band so "CROSS TO RETURN" stays readable while the roll
     * passes. The band is a UI rect (drawn behind text), and the scrolling
     * lines are culled a line-height above it, so no credit text competes with
     * the hint inside the band. Hint pushed before the roll (first-in-band draws
     * nearest) for good measure. */
    p3_render_push_rect_ui(o, 0, foot_y, SCREEN_W, (int16_t)(SCREEN_H - foot_y), COL_PANEL);
    text_center(o, (int16_t)(foot_y + 8), "CROSS TO RETURN", COL_TITLE);

    for (i = 0; i < CREDITS_COUNT; i++) {
        int16_t y = (int16_t)(SCREEN_H + i * CREDITS_LINE_H - p);
        uint16_t col;
        if (CREDITS[i].t[0] == '\0') {
            continue; /* spacer */
        }
        if (y < -CREDITS_LINE_H || y >= foot_y - CREDITS_LINE_H) {
            continue; /* off-screen or into the footer: cull */
        }
        col = (CREDITS[i].emph == 2u) ? COL_TITLE
            : (CREDITS[i].emph == 1u) ? COL_ACCENT
            : COL_DIM;
        text_center(o, y, CREDITS[i].t, col);
    }
}

static void draw_options(const P3RunnerShell *s, P3RenderList *o)
{
    char line[40];
    text_center(o, 36, "OPTIONS", COL_TITLE);
    snprintf(line, sizeof(line), "DIFFICULTY  %s", p3_runner_difficulty_name(s->difficulty));
    menu_item(o, 108, line, s->options_index == 0u);
    menu_item(o, 132, "BACK", s->options_index == 1u);
    text_center(o, 200, "LEFT RIGHT CHANGES", COL_DIM);
}

static void draw_scores(const P3RunnerShell *s, P3RenderList *o)
{
    char line[40];
    unsigned i;
    text_center(o, 24, "HIGH SCORES", COL_TITLE);
    text_center(o, 48, p3_runner_difficulty_name(s->difficulty), COL_ACCENT);
    for (i = 0; i < P3RS_TOP_N; i++) {
        snprintf(line, sizeof(line), "%u   %06u", i + 1u, (unsigned)s->scores[s->difficulty][i]);
        text_center(o, (int16_t)(76 + i * 20u), line, COL_TITLE);
    }
    text_center(o, 206, "CROSS TO RETURN", COL_DIM);
}

static void draw_pause(const P3RunnerShell *s, P3RenderList *o)
{
    p3_render_push_rect_ui(o, 84, 66, 152, 108, COL_PANEL);
    text_center(o, 78, "PAUSED", COL_TITLE);
    menu_item(o, 108, "RESUME", s->pause_index == 0u);
    menu_item(o, 128, "RESTART", s->pause_index == 1u);
    menu_item(o, 148, "QUIT TO TITLE", s->pause_index == 2u);
}

static void draw_result(const P3RunnerShell *s, P3RenderList *o)
{
    char line[32];
    const char *label = "CLEAR";
    if (s->last_outcome == P3_RUN_FELL) {
        label = "YOU FELL";
    } else if (s->last_outcome == P3_RUN_DOWNED) {
        label = "OUT OF FIDELITY";
    } else if (s->last_outcome == P3_RUN_MAXED) {
        label = "COURSE CLEAR";
    }
    p3_render_push_rect_ui(o, 40, 70, 240, 104, COL_PANEL);
    text_center(o, 80, label, COL_TITLE);
    snprintf(line, sizeof(line), "SCORE %06u", (unsigned)s->last_score);
    text_center(o, 108, line, COL_ACCENT);
    if (s->last_rank >= 0 && (s->frame / 16u) % 2u == 0u) {
        snprintf(line, sizeof(line), "NEW BEST  RANK %d", (int)s->last_rank + 1);
        text_center(o, 132, line, COL_SEL);
    }
    text_center(o, 156, "PRESS CROSS", COL_DIM);
}

void p3_runner_shell_build_render_list(const P3RunnerShell *s, P3RenderList *out, uint32_t anim_frame)
{
    uint16_t outline_flags = munchii_outline_flags(s);

    switch (s->state) {
    case P3RS_PLAYING:
        if (s->takeover_kind != P3_RENDER_EFFECT_NONE) {
            P3Runner source_scene = s->runner;
            /* The simulation has already applied the power change. Freeze the
             * scene in the fidelity that was visible at the instant of impact
             * so both the game and its card belong to the same era. */
            source_scene.fidelity = (uint8_t)(s->takeover_style + 1u);
            p3_runner_build_render_list(
                &source_scene, out, anim_frame, outline_flags
            );
            p3_render_push_effect(
                out,
                (P3RenderEffectKind)s->takeover_kind,
                s->takeover_style,
                s->takeover_age,
                P3RS_TAKEOVER_DURATION
            );
        } else {
            p3_runner_build_render_list(
                &s->runner, out, anim_frame, outline_flags
            );
            p3_debris_render(&s->debris, &s->runner, out);
        }
        break;
    case P3RS_PAUSED:
        p3_runner_build_render_list(&s->runner, out, anim_frame, outline_flags);
        draw_pause(s, out);
        break;
    case P3RS_RESULT:
        p3_runner_build_render_list(
            &s->runner, out, anim_frame,
            P3_RENDER_SPRITE_MUNCHII_OUTLINE_NONE
        );
        draw_result(s, out);
        break;
    case P3RS_TITLE:
        p3_render_list_init(out);
        p3_render_push_clear(out, COL_BG);
        draw_title(s, out);
        break;
    case P3RS_MENU:
        p3_render_list_init(out);
        p3_render_push_clear(out, COL_BG);
        draw_menu(s, out);
        break;
    case P3RS_OPTIONS:
        p3_render_list_init(out);
        p3_render_push_clear(out, COL_BG);
        draw_options(s, out);
        break;
    case P3RS_SCORES:
        p3_render_list_init(out);
        p3_render_push_clear(out, COL_BG);
        draw_scores(s, out);
        break;
    case P3RS_CREDITS:
        p3_render_list_init(out);
        p3_render_push_clear(out, COL_BG);
        draw_credits(s, out);
        break;
    default:
        p3_render_list_init(out);
        p3_render_push_clear(out, COL_BG);
        break;
    }
}
