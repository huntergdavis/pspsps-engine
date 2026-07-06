#include "p3_runner_shell.h"
#include "p3_runner_render.h"

#include <stdio.h>
#include <string.h>

#define RGB15(r, g, b) \
    ((uint16_t)(((uint16_t)(r) >> 3) | (((uint16_t)(g) >> 3) << 5) | (((uint16_t)(b) >> 3) << 10)))

#define SCREEN_W 320
#define TEXT_ADVANCE 8   /* matches the PS1 renderer's text advance */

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
    return (m == P3RS_MODE_ENDLESS) ? "ENDLESS" : "TUTORIAL";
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
    if (s->mode == P3RS_MODE_ENDLESS) {
        s->seed++;
        p3_runner_init(&s->runner, s->seed, s->difficulty);
    } else {
        p3_runner_init_level1(&s->runner, s->difficulty);
    }
}

/* ---- lifecycle ---- */

void p3_runner_shell_init(P3RunnerShell *s)
{
    memset(s, 0, sizeof(*s));
    s->state = P3RS_TITLE;
    s->difficulty = P3_RUN_STANDARD;
    s->mode = P3RS_MODE_TUTORIAL;
    s->seed = 1u;
    s->last_rank = -1;
}

void p3_runner_shell_step(P3RunnerShell *s, const P3Input *input)
{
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
        menu_nav(&s->menu_index, 3, input);
        if (pressed(input, P3_BUTTON_CROSS)) {
            if (idx == 0u) {
                start_run(s);
                s->state = P3RS_PLAYING;
            } else if (idx == 1u) {
                s->state = P3RS_OPTIONS;
                s->options_index = 0u;
            } else {
                s->state = P3RS_SCORES;
            }
        } else if (pressed(input, P3_BUTTON_CIRCLE)) {
            s->state = P3RS_TITLE;
        }
        break;
    }

    case P3RS_OPTIONS: {
        uint8_t idx = s->options_index;
        menu_nav(&s->options_index, 3, input);
        if (idx == 0u) {
            if (pressed(input, P3_BUTTON_RIGHT) || pressed(input, P3_BUTTON_CROSS)) {
                s->difficulty = (P3RunDifficulty)((s->difficulty + 1) % P3_RUN_DIFFICULTY_COUNT);
            } else if (pressed(input, P3_BUTTON_LEFT)) {
                s->difficulty = (P3RunDifficulty)((s->difficulty + P3_RUN_DIFFICULTY_COUNT - 1) % P3_RUN_DIFFICULTY_COUNT);
            }
        } else if (idx == 1u) {
            if (pressed(input, P3_BUTTON_LEFT) || pressed(input, P3_BUTTON_RIGHT) || pressed(input, P3_BUTTON_CROSS)) {
                s->mode = (uint8_t)((s->mode + 1) % P3RS_MODE_COUNT);
            }
        } else if (pressed(input, P3_BUTTON_CROSS)) {
            s->state = P3RS_MENU;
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

    case P3RS_PLAYING:
        if (pressed(input, P3_BUTTON_START)) {
            s->state = P3RS_PAUSED;
            s->pause_index = 0u;
            break;
        }
        {
            P3RunInput ri;
            ri.jump_pressed = (uint8_t)pressed(input, P3_BUTTON_CROSS);
            ri.jump_held = (input->held & P3_BUTTON_CROSS) != 0u ? 1u : 0u;
            ri.down_held = (input->held & P3_BUTTON_DOWN) != 0u ? 1u : 0u;
            p3_runner_step(&s->runner, &ri);
        }
        if (s->runner.outcome != P3_RUN_RUNNING) {
            s->last_score = s->runner.score;
            s->last_outcome = s->runner.outcome;
            s->last_rank = (int8_t)insert_score(s, s->difficulty, s->runner.score);
            s->state = P3RS_RESULT;
        }
        break;

    case P3RS_PAUSED: {
        uint8_t idx;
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
    menu_item(o, 104, "PLAY", s->menu_index == 0u);
    menu_item(o, 128, "OPTIONS", s->menu_index == 1u);
    menu_item(o, 152, "HIGH SCORES", s->menu_index == 2u);
}

static void draw_options(const P3RunnerShell *s, P3RenderList *o)
{
    char line[40];
    text_center(o, 36, "OPTIONS", COL_TITLE);
    snprintf(line, sizeof(line), "DIFFICULTY  %s", p3_runner_difficulty_name(s->difficulty));
    menu_item(o, 104, line, s->options_index == 0u);
    snprintf(line, sizeof(line), "MODE  %s", p3_runner_mode_name((P3RunnerMode)s->mode));
    menu_item(o, 128, line, s->options_index == 1u);
    menu_item(o, 152, "BACK", s->options_index == 2u);
    text_center(o, 208, "LEFT RIGHT CHANGES", COL_DIM);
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
    p3_render_push_rect(o, 84, 66, 152, 108, COL_PANEL);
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
    p3_render_push_rect(o, 40, 70, 240, 104, COL_PANEL);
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
    switch (s->state) {
    case P3RS_PLAYING:
        p3_runner_build_render_list(&s->runner, out, anim_frame);
        break;
    case P3RS_PAUSED:
        p3_runner_build_render_list(&s->runner, out, anim_frame);
        draw_pause(s, out);
        break;
    case P3RS_RESULT:
        p3_runner_build_render_list(&s->runner, out, anim_frame);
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
    default:
        p3_render_list_init(out);
        p3_render_push_clear(out, COL_BG);
        break;
    }
}
