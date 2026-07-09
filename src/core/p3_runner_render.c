#include "p3_runner_render.h"

#include <stdio.h>

/* Render fidelity tiers (command flags). Health 4..1 maps to tier 3..0:
 * 3 = animated sprite (placeholder pixels until the spritesheet lands),
 * 2 = high-res pixels, 1 = colour text, 0 = black & white text. */
#define RT_BW_TEXT 0u
#define RT_COLOR_TEXT 1u
#define RT_PIXEL 2u
#define RT_SPRITE 3u

#define RGB15(r, g, b) \
    ((uint16_t)(((uint16_t)(r) >> 3) | (((uint16_t)(g) >> 3) << 5) | (((uint16_t)(b) >> 3) << 10)))

#define SCREEN_W 320
#define SCREEN_H 240
#define TILE P3_RUN_TILE

/* Health 4..1 maps onto the render tier: 4 -> sprite, 3 -> pixels, 2 -> colour
 * text, 1 -> b&w text. The HUD pips always show exact health. */
static uint16_t tier_flag(uint8_t fidelity)
{
    if (fidelity >= 4u) {
        return RT_SPRITE;
    }
    if (fidelity == 3u) {
        return RT_PIXEL;
    }
    if (fidelity == 2u) {
        return RT_COLOR_TEXT;
    }
    return RT_BW_TEXT;
}

static uint16_t sky_color(uint16_t tier)
{
    if (tier == RT_SPRITE || tier == RT_PIXEL) {
        return RGB15(40, 44, 84);   /* dusk blue */
    }
    if (tier == RT_COLOR_TEXT) {
        return RGB15(8, 8, 20);     /* near-black so coloured text pops */
    }
    return RGB15(0, 0, 0);          /* b&w text on black */
}

static uint16_t body_color(uint16_t tier)
{
    if (tier == RT_SPRITE || tier == RT_PIXEL) {
        return RGB15(58, 48, 78);
    }
    if (tier == RT_COLOR_TEXT) {
        return RGB15(26, 26, 34);
    }
    return RGB15(20, 20, 20);
}

/* Is a world-x within the visible camera window (with a tile of margin)? */
static int visible_x(int32_t wx_px, int32_t cam)
{
    return wx_px > cam - TILE && wx_px < cam + SCREEN_W + TILE;
}

static uint16_t skyline_color(uint16_t tier)
{
    if (tier == RT_BW_TEXT) {
        return RGB15(60, 60, 60);
    }
    if (tier == RT_COLOR_TEXT) {
        return RGB15(40, 42, 62);
    }
    return RGB15(58, 64, 104);
}

static uint16_t window_color(uint16_t tier)
{
    if (tier == RT_BW_TEXT) {
        return RGB15(150, 150, 150);
    }
    return RGB15(236, 208, 96); /* warm lit windows */
}

/* Scale a BGR555 colour's brightness by pct (0..100), so far layers are dimmer. */
static uint16_t rgb15_scale(uint16_t c, int pct)
{
    int r = (c & 0x1F) * pct / 100;
    int g = ((c >> 5) & 0x1F) * pct / 100;
    int b = ((c >> 10) & 0x1F) * pct / 100;
    return (uint16_t)(r | (g << 5) | (b << 10));
}

/* One parallax layer of distant buildings (+ lit windows). `scroll` advances
 * with the camera; the layer moves at scroll*num/den, so smaller factors read as
 * farther/slower. All on the backdrop layer; windows are pushed before their
 * building so they sit in front of it (earlier-pushed draws nearer within a
 * band), and layers are pushed near-first so nearer layers occlude farther. */
static void draw_sky_layer(P3RenderList *out, int32_t scroll, int num, int den,
                           int spacing, int base_h, int var_h, int base_w, int var_w,
                           int horizon, uint16_t body, uint16_t win, int windows)
{
    int32_t par = (scroll * num) / den;
    int32_t first = par / spacing - 1;
    int32_t last = (par + SCREEN_W) / spacing + 1;
    int32_t i;

    for (i = first; i <= last; i++) {
        uint32_t h = ((uint32_t)i * 2654435761u) ^ ((uint32_t)num * 40503u);
        int bh = base_h + (int)((h >> 24) % (unsigned)(var_h > 0 ? var_h : 1));
        int bw = base_w + (int)((h >> 16) % (unsigned)(var_w > 0 ? var_w : 1));
        int16_t sx = (int16_t)(i * spacing - par);
        int16_t sy = (int16_t)(horizon - bh);
        if (windows) {
            /* Sparse lit windows on a fixed grid inside the building. The
             * lit/dark choice hashes the building id (h, stable per building)
             * with the window's LOCAL row/column index -- never the screen
             * position -- so each window stays put and scrolls with its building
             * instead of twinkling randomly every frame. Kept sparse so the whole
             * skyline stays well under the 512-command render-list budget. */
            int wr = 0;
            int wy;
            for (wy = sy + 5; wy <= horizon - 6; wy += 10, wr++) {
                int wc = 0;
                int wx;
                for (wx = (int)sx + 4; wx <= (int)sx + bw - 6; wx += 9, wc++) {
                    uint32_t wh = h ^ ((uint32_t)wc * 73u) ^ ((uint32_t)wr * 19u);
                    if ((wh & 3u) == 1u) { /* ~25% of window slots lit */
                        p3_render_push_rect_bg(out, (int16_t)wx, (int16_t)wy, 2, 3, win);
                    }
                }
            }
        }
        p3_render_push_rect_bg(out, sx, sy, (int16_t)bw, (int16_t)bh, body);
    }
}

/* Three parallax layers at distinct speeds (real parallax), near -> far. */
static void draw_skyline(P3RenderList *out, int32_t scroll, uint16_t tier)
{
    uint16_t base = skyline_color(tier);
    uint16_t win = window_color(tier);
    /* Layer speeds are num/den of the camera scroll. den 8 (was 5) slows every
     * layer to ~62% -- a calmer, more distant-feeling drift. */
    draw_sky_layer(out, scroll, 3, 8, 68, 42, 34, 32, 20, 158, rgb15_scale(base, 100), win, 1); /* near/fast */
    draw_sky_layer(out, scroll, 2, 8, 52, 30, 26, 26, 16, 142, rgb15_scale(base, 74), win, 1);  /* mid */
    draw_sky_layer(out, scroll, 1, 8, 40, 20, 18, 22, 12, 126, rgb15_scale(base, 52), win, 0);  /* far/slow */
}

/* HUD Y and side margins kept inside the PS1 top/side overscan so nothing is
 * clipped on a real TV or DuckStation's default crop. */
#define HUD_Y 18
#define HUD_MARGIN 16

static void draw_fidelity_pips(P3RenderList *out, uint8_t fidelity)
{
    int i;
    int16_t x = (int16_t)(SCREEN_W - HUD_MARGIN - (int)P3_RUN_MAX_FIDELITY * 10);
    for (i = 0; i < (int)P3_RUN_MAX_FIDELITY; i++) {
        uint16_t col = ((uint8_t)i < fidelity) ? RGB15(120, 240, 140) : RGB15(60, 60, 68);
        p3_render_push_rect_ui(out, (int16_t)(x + i * 10), HUD_Y, 8, 8, col);
    }
}

/* A thin outlined rectangle (4 UI rects), for screen lips / recesses. */
static void frame_outline(P3RenderList *out, int x, int y, int w, int h, int t, uint16_t c)
{
    p3_render_push_rect_ui(out, (int16_t)x, (int16_t)y, (int16_t)w, (int16_t)t, c);                 /* top */
    p3_render_push_rect_ui(out, (int16_t)x, (int16_t)(y + h - t), (int16_t)w, (int16_t)t, c);        /* bottom */
    p3_render_push_rect_ui(out, (int16_t)x, (int16_t)y, (int16_t)t, (int16_t)h, c);                  /* left */
    p3_render_push_rect_ui(out, (int16_t)(x + w - t), (int16_t)y, (int16_t)t, (int16_t)h, c);        /* right */
}

/* The picture "travels back through display tech" as fidelity drops: the visible
 * playfield shrinks inside a progressively larger period bezel, drawn as opaque
 * UI-layer rects over the game (so the shrinking window also adds challenge).
 *   4 -> full screen, no bezel
 *   3 -> thin modern LCD frame
 *   2 -> chunky 90s CRT (beige cabinet, side speaker grilles, power LED)
 *   1 -> 1950s set (small rounded greyscale screen, cabinet + control knobs)
 * The HUD (score text z=0, pips pushed before this) stays in front of the bezel. */
static void draw_bezel(P3RenderList *out, uint8_t fidelity)
{
    int ww;
    int wh;
    int wx;
    int wy;
    uint16_t cab;

    if (fidelity >= 4u) {
        return; /* full-fidelity: borderless */
    }
    if (fidelity == 3u) {
        ww = 312; wh = 232; cab = RGB15(14, 14, 18);        /* sleek near-black LCD */
    } else if (fidelity == 2u) {
        ww = 248; wh = 186; cab = RGB15(198, 190, 170);     /* 90s beige plastic */
    } else {
        ww = 192; wh = 144; cab = RGB15(96, 96, 96);        /* 50s greyscale cabinet */
    }
    wx = (SCREEN_W - ww) / 2;
    wy = (SCREEN_H - wh) / 2;

    /* Opaque cabinet: the four bands outside the viewport. */
    p3_render_push_rect_ui(out, 0, 0, SCREEN_W, (int16_t)wy, cab);
    p3_render_push_rect_ui(out, 0, (int16_t)(wy + wh), SCREEN_W, (int16_t)(SCREEN_H - (wy + wh)), cab);
    p3_render_push_rect_ui(out, 0, (int16_t)wy, (int16_t)wx, (int16_t)wh, cab);
    p3_render_push_rect_ui(out, (int16_t)(wx + ww), (int16_t)wy, (int16_t)(SCREEN_W - (wx + ww)), (int16_t)wh, cab);

    if (fidelity == 3u) {
        /* a single bright hairline = the LCD panel lip */
        frame_outline(out, wx, wy, ww, wh, 1, RGB15(90, 92, 108));
    } else if (fidelity == 2u) {
        int i;
        frame_outline(out, wx - 3, wy - 3, ww + 6, wh + 6, 3, RGB15(150, 144, 128)); /* bezel shadow */
        frame_outline(out, wx, wy, ww, wh, 2, RGB15(28, 28, 34));                    /* dark screen recess */
        /* speaker grilles: vertical slots down both side cheeks */
        for (i = 0; i < 3; i++) {
            int gx = 10 + i * 6;
            p3_render_push_rect_ui(out, (int16_t)gx, 92, 2, 56, RGB15(120, 116, 102));
            p3_render_push_rect_ui(out, (int16_t)(SCREEN_W - 12 - i * 6), 92, 2, 56, RGB15(120, 116, 102));
        }
        p3_render_push_rect_ui(out, (int16_t)(wx + ww - 8), (int16_t)(wy + wh + 8), 4, 4, RGB15(90, 240, 120)); /* power LED */
    } else {
        int c;
        int knob;
        frame_outline(out, wx, wy, ww, wh, 3, RGB15(36, 36, 36)); /* deep screen surround */
        /* fake the CRT's rounded corners with stepped cabinet blocks */
        for (c = 0; c < 4; c++) {
            int cx = (c & 1) ? (wx + ww - 6) : wx;
            int cy = (c & 2) ? (wy + wh - 6) : wy;
            p3_render_push_rect_ui(out, (int16_t)cx, (int16_t)cy, 6, 3, cab);
            p3_render_push_rect_ui(out, (int16_t)((c & 1) ? cx + 3 : cx), (int16_t)cy, 3, 6, cab);
        }
        /* two control knobs on the right cheek */
        for (knob = 0; knob < 2; knob++) {
            int kx = SCREEN_W - 40;
            int ky = 92 + knob * 40;
            p3_render_push_rect_ui(out, (int16_t)kx, (int16_t)ky, 16, 16, RGB15(150, 150, 150));
            p3_render_push_rect_ui(out, (int16_t)(kx + 6), (int16_t)(ky + 2), 4, 12, RGB15(40, 40, 40));
        }
    }
}

void p3_runner_build_render_list(const P3Runner *r, P3RenderList *out, uint32_t anim_frame)
{
    uint16_t tier = tier_flag(r->fidelity);
    int32_t cam = r->camera_x;
    int32_t rows = (int32_t)r->course.rows;
    int32_t tx0;
    int32_t tx1;
    int32_t tx;
    uint16_t i;
    char hud[24];

    p3_render_list_init(out);
    p3_render_push_clear(out, sky_color(tier));
    /* Parallax uses camera + accumulated loop shift so the backdrop scrolls
     * unbroken across practice wraps (foreground teleports; skyline pans on). */
    draw_skyline(out, cam + r->loop_shift, tier);

    /* Rooftops: one tinted surface tile plus a body rect per visible column. */
    tx0 = cam / TILE;
    if (tx0 < 0) {
        tx0 = 0;
    }
    tx1 = (cam + SCREEN_W) / TILE + 1;
    for (tx = tx0; tx < tx1 && tx < (int32_t)r->course.width_tiles; tx++) {
        int32_t roof = r->course.roof[tx];
        int16_t sx;
        int16_t sy;
        int16_t body_h;

        if (roof >= rows) {
            continue; /* open gap */
        }
        sx = (int16_t)(tx * TILE - cam);
        sy = (int16_t)(roof * TILE);
        body_h = (int16_t)((rows - roof) * TILE);
        if (body_h > SCREEN_H) {
            body_h = SCREEN_H;
        }
        /* Body first (lower priority), then the walkable surface tile on top. */
        p3_render_push_rect(out, sx, (int16_t)(sy + TILE), TILE, (int16_t)(body_h - TILE), body_color(tier));
        p3_render_push_tile(out, sx, sy, "brick", tier);
    }

    /* Static hazards. */
    for (i = 0; i < r->course.obstacle_count; i++) {
        const P3RunObstacle *o = &r->course.obstacles[i];
        if (!visible_x(p3_fixed_floor(o->x), cam)) {
            continue;
        }
        p3_render_push_sprite(out, (int16_t)((p3_fixed_floor(o->x)) - cam), (int16_t)(p3_fixed_floor(o->y)), "prickle", tier);
    }

    /* Steak treats (skip collected). */
    for (i = 0; i < r->course.treat_count; i++) {
        const P3RunTreat *t = &r->course.treats[i];
        if (t->taken || !visible_x(p3_fixed_floor(t->x), cam)) {
            continue;
        }
        p3_render_push_sprite(out, (int16_t)((p3_fixed_floor(t->x)) - cam), (int16_t)(p3_fixed_floor(t->y)), "steak", tier);
    }

    /* Patrolling birds. */
    for (i = 0; i < r->course.bird_count; i++) {
        const P3RunBird *b = &r->course.birds[i];
        if (!visible_x(p3_fixed_floor(b->x), cam)) {
            continue;
        }
        p3_render_push_sprite(out, (int16_t)((p3_fixed_floor(b->x)) - cam), (int16_t)(p3_fixed_floor(b->y)), "swooper", tier);
    }

    /* The runner, blinking during post-hit i-frames. Walk on the ground, the
     * jump-arc frames in the air, so the renderer picks the right animation. */
    if (!(r->invuln > 0u && (anim_frame / 4u) % 2u == 0u)) {
        const char *pid = r->player.grounded ? "munchii" : "munchii_jump";
        p3_render_push_sprite(
            out,
            (int16_t)((p3_fixed_floor(r->player.x)) - cam),
            (int16_t)(p3_fixed_floor(r->player.y)),
            pid,
            tier);
    }

    /* HUD: score (top-left) and fidelity pips (top-right), always full-colour,
     * kept below the top overscan so they aren't clipped. */
    snprintf(hud, sizeof(hud), "SCORE %u", (unsigned)r->score);
    p3_render_push_text(out, HUD_MARGIN, HUD_Y, hud, RGB15(232, 232, 255));
    draw_fidelity_pips(out, r->fidelity);

    /* Period bezel around the shrinking viewport (pushed after the pips so they
     * stay in front of the cabinet; score/banner text is z=0 and stays on top). */
    draw_bezel(out, r->fidelity);

    /* End-of-run banner. */
    if (r->outcome != P3_RUN_RUNNING) {
        const char *label = "CLEAR";
        if (r->outcome == P3_RUN_FELL) {
            label = "FELL";
        } else if (r->outcome == P3_RUN_DOWNED) {
            label = "DOWN";
        }
        p3_render_push_text(out, 120, 96, label, RGB15(255, 232, 120));
        p3_render_push_text(out, 92, 120, "PRESS CROSS", RGB15(232, 232, 255));
    }
}
