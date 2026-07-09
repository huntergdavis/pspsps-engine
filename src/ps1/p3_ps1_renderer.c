#include "p3_ps1_renderer.h"

#include "p3_game.h"
#include "p3_munchii.h"
#include "p3_munchii_sprite.h"
#include "p3_tv_bezel.h"

#include <stddef.h>
#include <string.h>
#include <psxapi.h>

#define P3_TEXT_SCALE 2
#define P3_TEXT_ADVANCE 8

/* Period-TV bezel textures live in free VRAM (the framebuffers occupy
 * x[0,320], y[0,480]). A 320-wide 4bpp texture is 80 VRAM columns. */
#define BEZEL_TEX_VX 640
#define BEZEL_TEX_VY 0
#define BEZEL_CLUT_VX 640
#define BEZEL_CLUT_VY 256
#define BEZEL_PAGE_COLS 64   /* VRAM cols per 4bpp texture page (256 texels) */

static void ps1_color(uint16_t color, uint8_t *r, uint8_t *g, uint8_t *b)
{
    *r = (uint8_t)((color & 0x1Fu) << 3u);
    *g = (uint8_t)(((color >> 5u) & 0x1Fu) << 3u);
    *b = (uint8_t)(((color >> 10u) & 0x1Fu) << 3u);
}

static uint16_t rgb15(uint8_t r, uint8_t g, uint8_t b)
{
    return (uint16_t)((r >> 3u) | ((g >> 3u) << 5u) | ((b >> 3u) << 10u));
}

static P3Ps1DrawBuffer *active_draw_buffer(P3Ps1Renderer *renderer)
{
    return &renderer->buffers[renderer->active_buffer];
}

static void reset_draw_buffer(P3Ps1Renderer *renderer)
{
    P3Ps1DrawBuffer *buffer = active_draw_buffer(renderer);
    ClearOTagR(buffer->ot, P3_PS1_OT_LENGTH);
    renderer->next_prim = (uint8_t *)buffer->prim_words;
    renderer->prim_limit = renderer->next_prim + P3_PS1_PRIM_BYTES;
    renderer->overflowed = 0u;
}

static void *alloc_prim(P3Ps1Renderer *renderer, int z, size_t size)
{
    P3Ps1DrawBuffer *buffer = active_draw_buffer(renderer);
    uint8_t *prim = renderer->next_prim;

    if (z < 0) {
        z = 0;
    } else if (z >= P3_PS1_OT_LENGTH) {
        z = P3_PS1_OT_LENGTH - 1;
    }

    size = (size + 3u) & ~((size_t)3u);
    if (prim + size > renderer->prim_limit) {
        renderer->overflowed = 1u;
        return 0;
    }

    addPrim(&buffer->ot[z], prim);
    renderer->next_prim = prim + size;
    return prim;
}

static void draw_rect(P3Ps1Renderer *renderer, int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color, int z)
{
    uint8_t r;
    uint8_t g;
    uint8_t b;
    TILE *tile;

    if (w <= 0 || h <= 0) {
        return;
    }

    tile = (TILE *)alloc_prim(renderer, z, sizeof(TILE));
    if (tile == 0) {
        return;
    }

    ps1_color(color, &r, &g, &b);
    setTile(tile);
    setXY0(tile, x, y);
    setWH(tile, w, h);
    setRGB0(tile, r, g, b);
}


static const char *glyph_rows(char ch)
{
    switch (ch) {
    case 'A': return "111101111101101";
    case 'B': return "110101110101110";
    case 'C': return "111100100100111";
    case 'D': return "110101101101110";
    case 'E': return "111100110100111";
    case 'F': return "111100110100100";
    case 'G': return "111100101101111";
    case 'H': return "101101111101101";
    case 'I': return "111010010010111";
    case 'J': return "001001001101111";
    case 'K': return "101101110101101";
    case 'L': return "100100100100111";
    case 'M': return "101111111101101";
    case 'N': return "101111111111101";
    case 'O': return "111101101101111";
    case 'P': return "111101111100100";
    case 'Q': return "111101101111001";
    case 'R': return "110101110101101";
    case 'S': return "111100111001111";
    case 'T': return "111010010010010";
    case 'U': return "101101101101111";
    case 'V': return "101101101101010";
    case 'W': return "101101111111101";
    case 'X': return "101101010101101";
    case 'Y': return "101101010010010";
    case 'Z': return "111001010100111";
    case '0': return "111101101101111";
    case '1': return "010110010010111";
    case '2': return "111001111100111";
    case '3': return "111001111001111";
    case '4': return "101101111001001";
    case '5': return "111100111001111";
    case '6': return "111100111101111";
    case '7': return "111001010010010";
    case '8': return "111101111101111";
    case '9': return "111101111001111";
    case '>': return "100010001010100";
    case '/': return "001001010100100";
    case '-': return "000000111000000";
    case ':': return "000010000010000";
    default: return 0;
    }
}

static void draw_text(P3Ps1Renderer *renderer, int16_t x, int16_t y, const char *text, uint16_t color)
{
    int16_t start_x = x;

    if (text == 0) {
        return;
    }

    while (*text != '\0') {
        char ch = *text++;
        const char *rows;

        if (ch == '\n') {
            x = start_x;
            y = (int16_t)(y + 6 * P3_TEXT_SCALE);
            continue;
        }
        if (ch >= 'a' && ch <= 'z') {
            ch = (char)(ch - 'a' + 'A');
        }
        if (ch == ' ') {
            x = (int16_t)(x + P3_TEXT_ADVANCE);
            continue;
        }

        rows = glyph_rows(ch);
        if (rows != 0) {
            for (int row = 0; row < 5; row++) {
                for (int col = 0; col < 3; col++) {
                    if (rows[row * 3 + col] == '1') {
                        draw_rect(
                            renderer,
                            (int16_t)(x + col * P3_TEXT_SCALE),
                            (int16_t)(y + row * P3_TEXT_SCALE),
                            P3_TEXT_SCALE,
                            P3_TEXT_SCALE,
                            color,
                            0
                        );
                    }
                }
            }
        }
        x = (int16_t)(x + P3_TEXT_ADVANCE);
    }
}

/* Runner render tiers (command flags), matching p3_runner_render.c. Health 4..1
 * maps to tier 3..0:
 *   3 = animated sprite (placeholder: high-res pixels until the spritesheet lands)
 *   2 = high-res pixels (the original detailed look)
 *   1 = colour text glyphs
 *   0 = black & white text glyphs
 * Text tiers use the SAME 3px cell grid as the pixel tiers, so the sprite is the
 * same size at every tier — only the per-cell fill (block vs glyph) changes. */
#define RT_BW_TEXT 0u
#define RT_COLOR_TEXT 1u
#define RT_PIXEL 2u
#define RT_SPRITE 3u

#define MUNCHII_HITBOX_W 12
#define MUNCHII_HITBOX_H 16

static int tier_is_text(uint16_t tier)
{
    return tier <= RT_COLOR_TEXT;
}

/* Shade a base RGB for a tier: full colour at the pixel tiers, dimmed colour at
 * colour-text, luma grey at b&w-text. */
static uint16_t tier_shade(uint16_t tier, uint8_t r, uint8_t g, uint8_t b)
{
    if (tier == RT_BW_TEXT) {
        uint8_t y = (uint8_t)((r * 30u + g * 59u + b * 11u) / 100u);
        return rgb15(y, y, y);
    }
    if (tier == RT_COLOR_TEXT) {
        return rgb15((uint8_t)(r * 3u / 4u), (uint8_t)(g * 3u / 4u), (uint8_t)(b * 3u / 4u));
    }
    return rgb15(r, g, b);
}

/* 3x5 glyphs (row-major, '1' = on) for the symbols in munchii's frames; letters
 * and digits fall back to glyph_rows(). */
static const char *sym_rows(char ch)
{
    switch (ch) {
    case '_': return "000000000000111";
    case '(': return "001010010010001";
    case ')': return "100010010010100";
    case '=': return "000111000111000";
    case '@': return "111101111100111";
    case '\\': return "100100010001001";
    case '|': return "010010010010010";
    case '^': return "010101000000000";
    case '.': return "000000000000010";
    case ',': return "000000000010100";
    default: return 0;
    }
}

/* Draw one character as a 3x5 glyph, `scale` px per cell. */
static void draw_char(P3Ps1Renderer *renderer, char ch, int16_t x, int16_t y, int scale, uint16_t color)
{
    char u = ch;
    const char *rows;
    int row;
    int col;

    if (ch == ' ' || ch == '\0') {
        return;
    }
    if (u >= 'a' && u <= 'z') {
        u = (char)(u - 'a' + 'A');
    }
    rows = glyph_rows(u);
    if (rows == 0) {
        rows = sym_rows(ch);
    }
    if (rows == 0) {
        return;
    }
    for (row = 0; row < 5; row++) {
        for (col = 0; col < 3; col++) {
            if (rows[row * 3 + col] == '1') {
                draw_rect(renderer, (int16_t)(x + col * scale), (int16_t)(y + row * scale),
                          (int16_t)scale, (int16_t)scale, color, 6); /* sprite band */
            }
        }
    }
}

static uint16_t tile_color(const char *id, uint16_t tier)
{
    if (strcmp(id, "crumble") == 0) {
        return tier_shade(tier, 196, 162, 72);
    }
    if (strcmp(id, "pipe") == 0) {
        return tier_shade(tier, 66, 156, 88);
    }
    if (strcmp(id, "brick") == 0) {
        return tier_shade(tier, 176, 74, 54);
    }
    return tier_shade(tier, 82, 160, 76);
}

/* A 3x3 micro-glyph ('1' = on, row-major) for the characters in munchii's ASCII
 * frames, so the text tiers fit the SAME 3px cell as the pixel tiers. */
/* Munchii across the fidelity ladder, from his ported ASCII frames, on a shared
 * 3px cell grid so his on-screen size is identical at every tier. SPRITE and
 * PIXEL fill each cell with a solid colour block; the text tiers fill each cell
 * with a 3x3 glyph of the frame character (beagle-coloured, or white for b&w). */
/* All Munchii tiers come from the same commissioned beagle frame, so they share
 * his silhouette. tier 4 draws the fine runs; tiers 3/2/1 draw the coarse cell
 * grid as solid blocks / colour glyphs / white glyphs (all on a 3px cell so the
 * dog is the same size at every tier). Bottom-centred on the hitbox. */
static void draw_munchii_tier(P3Ps1Renderer *renderer, int16_t sx, int16_t sy, int is_jump, uint16_t tier)
{
    /* Tier 4 (RT_SPRITE): the real 12-frame beagle sprite (run-length art from
     * the commissioned sheet), ~15 fps (advance every 4th 60Hz field). */
    if (tier == RT_SPRITE) {
        uint16_t nf = is_jump ? P3_MUNCHII_SPR_JUMP_FRAMES : P3_MUNCHII_SPR_WALK_FRAMES;
        uint16_t fi = (uint16_t)((renderer->frame_counter / 4u) % (nf == 0u ? 1u : nf));
        const P3MunchiiSprFrame *f = is_jump ? &P3_MUNCHII_SPR_JUMP[fi] : &P3_MUNCHII_SPR_WALK[fi];
        int ox = sx + MUNCHII_HITBOX_W / 2 - f->w / 2;
        int oy = sy + MUNCHII_HITBOX_H - f->h;
        uint16_t k;
        for (k = 0; k < f->run_count; k++) {
            const P3MunchiiRun *rn = &f->runs[k];
            draw_rect(renderer, (int16_t)(ox + rn->x), (int16_t)(oy + rn->y),
                      (int16_t)rn->len, 1, P3_MUNCHII_SPR_PALETTE[rn->color], 6);
        }
        return;
    }

    /* Tiers 1-2 (colour / b&w text): the frame drawn as ACTUAL characters via
     * the 3x5 font -- readable letters and symbols, console / "matrix" style, so
     * the game visibly degrades into text as health falls. Each frame char is a
     * real glyph (adv px apart, rowh px per line), bottom-centred on the hitbox.
     * b&w = white on the console; colour = the art's own palette. */
    if (tier_is_text(tier)) {
        const char *anim = is_jump ? "jump" : "walk";
        uint16_t nf = p3_munchii_frame_count(anim);
        uint16_t fi = (uint16_t)((renderer->frame_counter / 6u) % (nf == 0u ? 1u : nf));
        /* Tight spacing so 19 cols x 6 rows fit the beagle's compact box
         * (~38x24, same baseline as the sprite) -- all four tiers stay one
         * size. Glyphs are 3x5, so adv 2 / rowh 4 packs them densely. */
        const int adv = 2;
        const int rowh = 4;
        int ox = sx + MUNCHII_HITBOX_W / 2 - (P3_MUNCHII_COLS * adv) / 2;
        int oy = sy + MUNCHII_HITBOX_H - P3_MUNCHII_ROWS * rowh;
        int row;
        int col;
        for (row = 0; row < P3_MUNCHII_ROWS; row++) {
            const char *rs = p3_munchii_row(anim, fi, (uint16_t)row);
            for (col = 0; col < P3_MUNCHII_COLS; col++) {
                char ch = rs[col];
                uint16_t color;
                uint8_t r;
                uint8_t g;
                uint8_t b;
                if (ch == '\0' || ch == ' ') {
                    continue;
                }
                if (tier == RT_BW_TEXT) {
                    color = rgb15(220, 220, 220);
                } else {
                    p3_munchii_rgb(ch, &r, &g, &b);
                    color = rgb15(r, g, b);
                }
                draw_char(renderer, ch, (int16_t)(ox + col * adv), (int16_t)(oy + row * rowh), 1, color);
            }
        }
        return;
    }

    /* Tier 3 (pixel): the ORIGINAL munchii char art (19x6, the user's own art),
     * stretched/skewed to the beagle's on-screen box so it shares the gold
     * standard's proportions instead of being a flat loaf. The old art at a
     * fixed 3px cell was ~57x18; mapping the 19x6 grid into the beagle box
     * (~28x25) compresses it horizontally and stretches it vertically -> a
     * taller, less-wide munchii, one solid colour block per cell. */
    {
        const char *anim = is_jump ? "jump" : "walk";
        uint16_t nf = p3_munchii_frame_count(anim);
        uint16_t fi = (uint16_t)((renderer->frame_counter / 6u) % (nf == 0u ? 1u : nf));
        const P3MunchiiSprFrame *box = is_jump ? &P3_MUNCHII_SPR_JUMP[0] : &P3_MUNCHII_SPR_WALK[0];
        int W = box->w;   /* target box = the beagle's footprint */
        int H = box->h;
        int bx = sx + MUNCHII_HITBOX_W / 2 - W / 2;
        int by = sy + MUNCHII_HITBOX_H - H;
        int row;
        int col;

        for (row = 0; row < P3_MUNCHII_ROWS; row++) {
            const char *rs = p3_munchii_row(anim, fi, (uint16_t)row);
            int y0 = by + row * H / P3_MUNCHII_ROWS;
            int cellh = (by + (row + 1) * H / P3_MUNCHII_ROWS) - y0;
            if (cellh < 1) {
                cellh = 1;
            }
            for (col = 0; col < P3_MUNCHII_COLS; col++) {
                char ch = rs[col];
                int x0;
                int cellw;
                uint16_t color;
                uint8_t r;
                uint8_t g;
                uint8_t b;
                if (ch == '\0' || ch == ' ') {
                    continue;
                }
                x0 = bx + col * W / P3_MUNCHII_COLS;
                cellw = (bx + (col + 1) * W / P3_MUNCHII_COLS) - x0;
                if (cellw < 1) {
                    cellw = 1;
                }
                p3_munchii_rgb(ch, &r, &g, &b);
                color = rgb15(r, g, b);
                draw_rect(renderer, (int16_t)x0, (int16_t)y0, (int16_t)cellw, (int16_t)cellh, color, 6);
            }
        }
    }
}

static void draw_prickle(P3Ps1Renderer *renderer, int16_t x, int16_t y, uint16_t tier)
{
    if (tier_is_text(tier)) {
        uint16_t c = (tier == RT_BW_TEXT) ? rgb15(220, 220, 220) : rgb15(210, 110, 190);
        draw_char(renderer, 'X', (int16_t)(x + 2), y, 3, c); /* a hazard reads as X */
        return;
    }
    draw_rect(renderer, (int16_t)(x + 2), (int16_t)(y + 6), 14, 10, tier_shade(tier, 122, 60, 120), 6);
    draw_rect(renderer, x, (int16_t)(y + 3), 4, 4, tier_shade(tier, 198, 90, 178), 5);
    draw_rect(renderer, (int16_t)(x + 7), y, 4, 6, tier_shade(tier, 198, 90, 178), 5);
    draw_rect(renderer, (int16_t)(x + 15), (int16_t)(y + 3), 4, 4, tier_shade(tier, 198, 90, 178), 5);
}

static void draw_steak(P3Ps1Renderer *renderer, int16_t x, int16_t y, uint16_t tier)
{
    if (tier_is_text(tier)) {
        uint16_t c = (tier == RT_BW_TEXT) ? rgb15(220, 220, 220) : rgb15(232, 120, 110);
        draw_char(renderer, '=', (int16_t)(x + 2), (int16_t)(y + 2), 3, c);
        return;
    }
    draw_rect(renderer, x, (int16_t)(y + 4), 18, 10, tier_shade(tier, 236, 214, 196), 6);
    draw_rect(renderer, (int16_t)(x + 4), (int16_t)(y + 6), 10, 6, tier_shade(tier, 188, 64, 52), 5);
}

static void draw_swooper(P3Ps1Renderer *renderer, int16_t x, int16_t y, uint16_t tier)
{
    if (tier_is_text(tier)) {
        uint16_t c = (tier == RT_BW_TEXT) ? rgb15(220, 220, 220) : rgb15(200, 180, 224);
        draw_char(renderer, 'W', (int16_t)(x + 2), (int16_t)(y + 2), 3, c); /* wings */
        return;
    }
    draw_rect(renderer, x, (int16_t)(y + 8), 12, 6, tier_shade(tier, 150, 120, 168), 6);
    draw_rect(renderer, (int16_t)(x + 18), (int16_t)(y + 8), 12, 6, tier_shade(tier, 150, 120, 168), 6);
    draw_rect(renderer, (int16_t)(x + 10), (int16_t)(y + 6), 10, 10, tier_shade(tier, 208, 196, 224), 5);
    draw_rect(renderer, (int16_t)(x + 12), (int16_t)(y + 9), 2, 2, rgb15(20, 16, 24), 4);
    draw_rect(renderer, (int16_t)(x + 17), (int16_t)(y + 9), 2, 2, rgb15(20, 16, 24), 4);
}

/* The runner renders everything procedurally (no texture uploads), so there is
 * no VRAM/tpage/DMA transfer path here to harden — see docs/HARDWARE_HARDENING.md. */
static void draw_sprite(P3Ps1Renderer *renderer, const P3RenderCommand *command)
{
    uint16_t tier = command->flags;

    if (strcmp(command->id, "munchii") == 0) {
        draw_munchii_tier(renderer, command->x, command->y, 0, tier);
    } else if (strcmp(command->id, "munchii_jump") == 0) {
        draw_munchii_tier(renderer, command->x, command->y, 1, tier);
    } else if (strcmp(command->id, "prickle") == 0) {
        draw_prickle(renderer, command->x, command->y, tier);
    } else if (strcmp(command->id, "steak") == 0) {
        draw_steak(renderer, command->x, command->y, tier);
    } else if (strcmp(command->id, "swooper") == 0) {
        draw_swooper(renderer, command->x, command->y, tier);
    } else {
        draw_rect(renderer, command->x, command->y, 16, 16, rgb15(220, 220, 220), 2);
    }
}

static void apply_clear_color(P3Ps1Renderer *renderer, const P3RenderList *list)
{
    P3Ps1DrawBuffer *buffer = active_draw_buffer(renderer);
    uint8_t r = 0u;
    uint8_t g = 0u;
    uint8_t b = 0u;

    for (uint32_t i = 0u; i < list->count; i++) {
        if (list->commands[i].type == P3_RENDER_CLEAR) {
            ps1_color(list->commands[i].color, &r, &g, &b);
            break;
        }
    }

    setRGB0(&buffer->draw, r, g, b);
    buffer->draw.isbg = 1;
}

void p3_ps1_renderer_init(P3Ps1Renderer *renderer, const P3Ps1Assets *assets)
{
    memset(renderer, 0, sizeof(*renderer));
    renderer->assets = assets;

    ResetGraph(0);
    SetVideoMode(MODE_NTSC);

    SetDefDrawEnv(&renderer->buffers[0].draw, 0, 0, P3_PS1_SCREEN_W, P3_PS1_SCREEN_H);
    SetDefDispEnv(&renderer->buffers[0].disp, 0, 0, P3_PS1_SCREEN_W, P3_PS1_SCREEN_H);
    SetDefDrawEnv(&renderer->buffers[1].draw, 0, P3_PS1_SCREEN_H, P3_PS1_SCREEN_W, P3_PS1_SCREEN_H);
    SetDefDispEnv(&renderer->buffers[1].disp, 0, P3_PS1_SCREEN_H, P3_PS1_SCREEN_W, P3_PS1_SCREEN_H);

    renderer->active_buffer = 0;
    renderer->bezel_tier = 0xFFu; /* nothing uploaded yet */
    reset_draw_buffer(renderer);
    SetDispMask(1);
}

/* Upload a tier's full-res 4bpp cabinet texture + the shared CLUT to VRAM. Once
 * per tier change only. LoadImage drives DMA, so bracket it with DrawSync per
 * HARDWARE_HARDENING.md so it cannot race an in-flight OT. */
static void upload_bezel_tier(P3Ps1Renderer *renderer, uint8_t tier)
{
    RECT tr;
    RECT cr;

    if (tier >= 3u || renderer->bezel_tier == tier) {
        return;
    }
    DrawSync(0);
    tr.x = BEZEL_TEX_VX;
    tr.y = BEZEL_TEX_VY;
    tr.w = P3_TV_BEZEL_TEX_W / 4; /* 4bpp: 4 texels per 16-bit VRAM word */
    tr.h = P3_TV_BEZEL_TEX_H;
    LoadImage(&tr, (const uint32_t *)P3_TV_BEZEL_TEX[tier]);
    DrawSync(0);
    cr.x = BEZEL_CLUT_VX;
    cr.y = BEZEL_CLUT_VY;
    cr.w = 16;
    cr.h = 1;
    LoadImage(&cr, (const uint32_t *)P3_TV_BEZEL_CLUT);
    DrawSync(0);
    renderer->bezel_tier = tier;
}

/* Draw the period bezel as two textured quads (split at the 256-texel 4bpp page
 * edge), z=1 so it occludes the world but sits behind the HUD text. CLUT index 0
 * (0x0000) is transparent, so the screen hole shows the live game. */
static void draw_bezel_tier(P3Ps1Renderer *renderer, uint8_t tier)
{
    int clut = getClut(BEZEL_CLUT_VX, BEZEL_CLUT_VY);
    int half;

    if (tier >= 3u) {
        return;
    }
    for (half = 0; half < 2; half++) {
        int sx0 = half ? 256 : 0;
        int sx1 = half ? P3_TV_BEZEL_TEX_W : 256;
        int tpx = BEZEL_TEX_VX + (half ? BEZEL_PAGE_COLS : 0);
        int umax = sx1 - sx0 - 1;
        int vmax = P3_TV_BEZEL_TEX_H - 1;
        POLY_FT4 *q = (POLY_FT4 *)alloc_prim(renderer, 1, sizeof(POLY_FT4));
        if (q == 0) {
            return;
        }
        setPolyFT4(q);
        setRGB0(q, 128, 128, 128); /* neutral texture modulation */
        setXY4(q, sx0, 0, sx1, 0, sx0, P3_TV_BEZEL_TEX_H, sx1, P3_TV_BEZEL_TEX_H);
        setUV4(q, 0, 0, umax, 0, 0, vmax, umax, vmax);
        q->tpage = getTPage(0, 0, tpx, BEZEL_TEX_VY); /* 0 = 4bpp */
        q->clut = (uint16_t)clut;
    }
}

void p3_ps1_renderer_render(P3Ps1Renderer *renderer, const P3RenderList *list)
{
    P3Ps1DrawBuffer *draw_buffer;
    P3Ps1DrawBuffer *disp_buffer;

    reset_draw_buffer(renderer);
    apply_clear_color(renderer, list);

    /* Pre-pass: if a bezel tier is requested and differs from what's in VRAM,
     * upload it before building the OT (keeps the DMA upload off the draw path). */
    for (uint32_t i = 0u; i < list->count; i++) {
        if (list->commands[i].type == P3_RENDER_BEZEL) {
            upload_bezel_tier(renderer, (uint8_t)list->commands[i].flags);
            break;
        }
    }

    /* Surface a prim-buffer overflow (HARDWARE_HARDENING.md: a dropped-primitive
     * frame must not be invisible) — a red corner marker if the last frame ran
     * the prim buffer dry. */
    if (renderer->last_overflowed != 0u) {
        draw_rect(renderer, 2, 2, 5, 5, rgb15(255, 0, 0), 0);
    }

    for (uint32_t i = 0u; i < list->count; i++) {
        const P3RenderCommand *command = &list->commands[i];
        switch (command->type) {
        case P3_RENDER_CLEAR:
            break;
        case P3_RENDER_RECT:
            /* Layered by flags: UI (menus/HUD) in front of the world, backdrop
             * (parallax skyline) behind it, everything else the floor layer.
             * Lower OT z = nearer the front. */
            {
                int z = 7; /* world floor */
                if ((command->flags & (uint16_t)P3_RENDER_LAYER_UI) != 0u) {
                    z = 1;
                } else if ((command->flags & (uint16_t)P3_RENDER_LAYER_BACKDROP) != 0u) {
                    z = 9;
                }
                draw_rect(renderer, command->x, command->y, command->w, command->h, command->color, z);
            }
            break;
        case P3_RENDER_TEXT:
            draw_text(renderer, command->x, command->y, command->id, command->color);
            break;
        case P3_RENDER_SPRITE:
            draw_sprite(renderer, command);
            break;
        case P3_RENDER_TILE:
            draw_rect(renderer, command->x, command->y, P3_TILE_SIZE, P3_TILE_SIZE, tile_color(command->id, command->flags), 8);
            break;
        case P3_RENDER_BEZEL:
            draw_bezel_tier(renderer, (uint8_t)command->flags);
            break;
        }
    }

    draw_buffer = active_draw_buffer(renderer);
    disp_buffer = &renderer->buffers[renderer->active_buffer ^ 1];

    DrawSync(0);
    VSync(0);
    PutDispEnv(&disp_buffer->disp);
    DrawOTagEnv(&draw_buffer->ot[P3_PS1_OT_LENGTH - 1], &draw_buffer->draw);

    renderer->last_overflowed = renderer->overflowed;
    renderer->active_buffer ^= 1;
    renderer->frame_counter++;
}
