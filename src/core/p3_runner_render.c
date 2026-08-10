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
#define CRT_VIEWPORT_WORLD_INSET 24
#define FIFTIES_VIEWPORT_WORLD_Y_OFFSET (-12)
#define CRT_VIEWPORT_WORLD_Y_OFFSET (-8)
#define SKYLINE_BASE_Y (SCREEN_H + TILE)
/* Roof parity and the five-column facade rhythm repeat every ten columns.
 * Keeping the continuous key in this range also prevents a long-running
 * practice loop from wrapping the render-command field arbitrarily. */
#define BUILDING_PATTERN_PERIOD 10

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

/* Level 2's CRT opening begins at screen x=95. The runner's normal camera
 * framing places Munchii at x=96, clipping the left half of his sprite. Shift
 * the world as a whole into that opening without changing simulation camera
 * state or the other display tiers. */
static int32_t viewport_world_inset(uint8_t fidelity)
{
    return fidelity == 2u ? CRT_VIEWPORT_WORLD_INSET : 0;
}

/* The approved period-TV art is an overlay with a transparent screen hole, not
 * a true scaled viewport. Lower rooftops fit the LCD and borderless tiers as-is;
 * lift the two deeper cabinets just enough to keep Munchii and roof items above
 * their rounded lower bezels. This is presentation-only: collision never varies
 * with fidelity. */
static int32_t viewport_world_y_offset(uint8_t fidelity)
{
    if (fidelity == 1u) {
        return FIFTIES_VIEWPORT_WORLD_Y_OFFSET;
    }
    if (fidelity == 2u) {
        return CRT_VIEWPORT_WORLD_Y_OFFSET;
    }
    return 0;
}

static uint16_t sky_color(uint16_t tier)
{
    if (tier == RT_SPRITE || tier == RT_PIXEL) {
        return RGB15(40, 44, 84);   /* dusk blue */
    }
    if (tier == RT_COLOR_TEXT) {
        return RGB15(12, 14, 30);   /* faded analog blue-black */
    }
    return RGB15(0, 0, 0);          /* 1950s broadcast: true black field */
}

/* Is a world-x within the visible camera window (with a tile of margin)? */
static int visible_x(int32_t wx_px, int32_t cam)
{
    return wx_px > cam - TILE && wx_px < cam + SCREEN_W + TILE;
}

static uint16_t skyline_color(uint16_t tier)
{
    if (tier == RT_BW_TEXT) {
        return RGB15(78, 78, 78);   /* silver city against the black field */
    }
    if (tier == RT_COLOR_TEXT) {
        return RGB15(48, 56, 88);   /* dusty indigo broadcast skyline */
    }
    return RGB15(58, 64, 104);
}

static uint16_t window_color(uint16_t tier)
{
    if (tier == RT_BW_TEXT) {
        return RGB15(224, 224, 224); /* bright monochrome broadcast lights */
    }
    return RGB15(210, 170, 92); /* softened amber CRT windows */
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
                           int spacing, int top_anchor, int var_h,
                           int base_w, int var_w,
                           uint16_t body, uint16_t win, int windows)
{
    int32_t par = (scroll * num) / den;
    int32_t first = par / spacing - 1;
    int32_t last = (par + SCREEN_W) / spacing + 1;
    int32_t i;

    for (i = first; i <= last; i++) {
        uint32_t h = ((uint32_t)i * 2654435761u) ^ ((uint32_t)num * 40503u);
        int16_t sy = (int16_t)(
            top_anchor - (int)((h >> 24) % (unsigned)(var_h > 0 ? var_h : 1))
        );
        int bh = SKYLINE_BASE_Y - sy;
        int bw = base_w + (int)((h >> 16) % (unsigned)(var_w > 0 ? var_w : 1));
        int16_t sx = (int16_t)(i * spacing - par);
        if (windows) {
            /* Sparse lit windows on a fixed grid inside the building. The
             * lit/dark choice hashes the building id (h, stable per building)
             * with the window's LOCAL row/column index -- never the screen
             * position -- so each window stays put and scrolls with its building
             * instead of twinkling randomly every frame. Kept sparse so the whole
             * skyline stays well under the 512-command render-list budget. */
            int wr = 0;
            int wy;
            for (wy = sy + 5; wy <= SCREEN_H - 6; wy += 10, wr++) {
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
    draw_sky_layer(out, scroll, 3, 8, 68, 116, 34, 32, 20,
                   rgb15_scale(base, 100), win, 1); /* near/fast */
    draw_sky_layer(out, scroll, 2, 8, 52, 112, 26, 26, 16,
                   rgb15_scale(base, 74), win, 1);  /* mid */
    draw_sky_layer(out, scroll, 1, 8, 40, 106, 18, 22, 12,
                   rgb15_scale(base, 52), win, 0);  /* far/slow */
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

/* The picture "travels back through display tech" as fidelity drops: the visible
 * playfield shrinks inside a progressively larger period TV, drawn from real art
 * (tools/gen_bezel.py -> p3_tv_bezel.h). We only signal the tier here (one render
 * command); the PS1 renderer expands it to its many run-length rects, since a
 * full cabinet is far more prims than the render-list cap.
 *   4 -> full screen, no bezel   3 -> flat-panel LCD
 *   2 -> 90s CRT                 1 -> 1950s console
 * The HUD (score text z=0, pips pushed before this) stays in front of the bezel. */
static void draw_bezel(P3RenderList *out, uint8_t fidelity)
{
    if (fidelity == 0u || fidelity >= 4u) {
        return; /* full-fidelity (or dead): borderless */
    }
    p3_render_push_bezel(out, (uint16_t)(fidelity - 1u)); /* 3->LCD(2) 2->CRT(1) 1->50s(0) */
}

void p3_runner_build_render_list(const P3Runner *r, P3RenderList *out,
                                 uint32_t anim_frame,
                                 uint16_t munchii_outline_flags)
{
    uint16_t tier = tier_flag(r->fidelity);
    uint16_t munchii_flags = tier;
    int32_t cam = r->camera_x - viewport_world_inset(r->fidelity);
    int32_t world_y_offset = viewport_world_y_offset(r->fidelity);
    int32_t rows = (int32_t)r->course.rows;
    int32_t tx0;
    int32_t tx1;
    int32_t tx;
    uint16_t i;
    char hud[24];

    p3_render_list_init(out);
    (void)anim_frame;
    munchii_flags |= munchii_outline_flags &
        (P3_RENDER_SPRITE_MUNCHII_OUTLINE_MASK |
         P3_RENDER_SPRITE_MUNCHII_OUTLINE_PHASE_MASK);
    p3_render_push_clear(out, sky_color(tier));
    /* Parallax uses camera + accumulated loop shift so the backdrop scrolls
     * unbroken across practice wraps (foreground teleports; skyline pans on). */
    draw_skyline(out, cam + r->loop_shift, tier);

    /* Rooftops: collision stays in course.roof[]. One compact render command
     * describes each visible solid column; the platform backend expands it
     * into era-specific roof and facade tiles. */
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
        uint16_t building_flags = tier;
        uint16_t pattern_column;

        if (roof >= rows) {
            continue; /* open gap */
        }
        sx = (int16_t)(tx * TILE - cam);
        sy = (int16_t)(roof * TILE + world_y_offset);
        body_h = (int16_t)((rows - roof) * TILE);
        if (body_h > SCREEN_H) {
            body_h = SCREEN_H;
        }
        if (tx == 0 || r->course.roof[tx - 1] != roof) {
            building_flags |= P3_RENDER_BUILDING_EDGE_LEFT;
        }
        if (tx + 1 >= (int32_t)r->course.width_tiles ||
                r->course.roof[tx + 1] != roof) {
            building_flags |= P3_RENDER_BUILDING_EDGE_RIGHT;
        }
        /* Practice wraps local collision coordinates back to its runway, but
         * loop_shift preserves continuous travel. Seed facade art from that
         * continuous coordinate so the identical foreground does not repaint
         * itself on the wrap field. */
        pattern_column = (uint16_t)(
            ((uint32_t)tx % BUILDING_PATTERN_PERIOD +
             (uint32_t)(r->loop_shift / TILE) % BUILDING_PATTERN_PERIOD) %
            BUILDING_PATTERN_PERIOD
        );
        p3_render_push_building_column(
            out, sx, sy, body_h, pattern_column, building_flags
        );
    }

    /* Static hazards. */
    for (i = 0; i < r->course.obstacle_count; i++) {
        const P3RunObstacle *o = &r->course.obstacles[i];
        if (!visible_x(p3_fixed_floor(o->x), cam)) {
            continue;
        }
        p3_render_push_sprite(
            out,
            (int16_t)(p3_fixed_floor(o->x) - cam),
            (int16_t)(p3_fixed_floor(o->y) + world_y_offset),
            "prickle",
            tier
        );
    }

    /* Steak treats (skip collected). */
    for (i = 0; i < r->course.treat_count; i++) {
        const P3RunTreat *t = &r->course.treats[i];
        if (t->taken || !visible_x(p3_fixed_floor(t->x), cam)) {
            continue;
        }
        p3_render_push_sprite(
            out,
            (int16_t)(p3_fixed_floor(t->x) - cam),
            (int16_t)(p3_fixed_floor(t->y) + world_y_offset),
            "steak",
            tier
        );
    }

    /* Patrolling birds. */
    for (i = 0; i < r->course.bird_count; i++) {
        const P3RunBird *b = &r->course.birds[i];
        if (!visible_x(p3_fixed_floor(b->x), cam)) {
            continue;
        }
        p3_render_push_sprite(
            out,
            (int16_t)(p3_fixed_floor(b->x) - cam),
            (int16_t)(p3_fixed_floor(b->y) + world_y_offset),
            "swooper",
            tier
        );
    }

    /* Walk on the ground and use jump-arc frames in the air. Hit feedback is
     * now the persistent white outline, so Munchii never blinks out. */
    {
        const char *pid = r->player.grounded ? "munchii" : "munchii_jump";
        p3_render_push_sprite(
            out,
            (int16_t)((p3_fixed_floor(r->player.x)) - cam),
            (int16_t)(p3_fixed_floor(r->player.y) + world_y_offset),
            pid,
            munchii_flags);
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

int32_t p3_runner_render_camera(const P3Runner *r)
{
    return r->camera_x - viewport_world_inset(r->fidelity);
}

int32_t p3_runner_render_world_y_offset(const P3Runner *r)
{
    return viewport_world_y_offset(r->fidelity);
}
