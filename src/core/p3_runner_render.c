#include "p3_runner_render.h"

#include <stdio.h>

/* Render fidelity tiers (command flags), high to low, as the PS1 renderer draws
 * them: 3 = high-res pixels, 2 = chunky 8-bit, 1 = colour text, 0 = b&w text.
 * This is the health ladder: full-health art degrades toward monochrome text. */
#define RT_BW_TEXT 0u
#define RT_COLOR_TEXT 1u
#define RT_8BIT 2u
#define RT_HIGH 3u

#define RGB15(r, g, b) \
    ((uint16_t)(((uint16_t)(r) >> 3) | (((uint16_t)(g) >> 3) << 5) | (((uint16_t)(b) >> 3) << 10)))

#define SCREEN_W 320
#define SCREEN_H 240
#define TILE P3_RUN_TILE

/* Health 1..4 maps straight onto the render tier: 4 -> high, 3 -> 8-bit,
 * 2 -> colour text, 1 -> b&w text. The HUD pips always show exact health. */
static uint16_t tier_flag(uint8_t fidelity)
{
    if (fidelity >= 4u) {
        return RT_HIGH;
    }
    if (fidelity == 3u) {
        return RT_8BIT;
    }
    if (fidelity == 2u) {
        return RT_COLOR_TEXT;
    }
    return RT_BW_TEXT;
}

static uint16_t sky_color(uint16_t tier)
{
    if (tier == RT_HIGH) {
        return RGB15(40, 44, 84);   /* dusk blue */
    }
    if (tier == RT_8BIT) {
        return RGB15(24, 32, 96);   /* punchy 8-bit blue */
    }
    if (tier == RT_COLOR_TEXT) {
        return RGB15(8, 8, 20);     /* near-black so coloured text pops */
    }
    return RGB15(0, 0, 0);          /* b&w text on black */
}

static uint16_t body_color(uint16_t tier)
{
    if (tier == RT_HIGH) {
        return RGB15(58, 48, 78);
    }
    if (tier == RT_8BIT) {
        return RGB15(40, 40, 120);
    }
    if (tier == RT_COLOR_TEXT) {
        return RGB15(26, 26, 34);
    }
    return RGB15(24, 24, 24);
}

/* Is a world-x within the visible camera window (with a tile of margin)? */
static int visible_x(int32_t wx_px, int32_t cam)
{
    return wx_px > cam - TILE && wx_px < cam + SCREEN_W + TILE;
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
        p3_render_push_rect(out, (int16_t)(x + i * 10), HUD_Y, 8, 8, col);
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
