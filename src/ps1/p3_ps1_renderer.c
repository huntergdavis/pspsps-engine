#include "p3_ps1_renderer.h"

#include "p3_game.h"
#include "p3_munchii.h"

#include <stddef.h>
#include <string.h>
#include <psxapi.h>

#define P3_TEXT_SCALE 2
#define P3_TEXT_ADVANCE 8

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

/* Runner render tiers (command flags), matching p3_runner_render.c:
 * 3 = high-res pixels, 2 = chunky 8-bit, 1 = colour text, 0 = b&w text. */
#define RT_BW_TEXT 0u
#define RT_COLOR_TEXT 1u
#define RT_8BIT 2u
#define RT_HIGH 3u

#define MUNCHII_HITBOX_W 12
#define MUNCHII_HITBOX_H 16

static int tier_is_text(uint16_t tier)
{
    return tier <= RT_COLOR_TEXT;
}

/* Shade a base RGB for a tier: full at high/8-bit, dimmed at colour-text, luma
 * grey at b&w-text. */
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
                          (int16_t)scale, (int16_t)scale, color, 2);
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

/* Munchii across the fidelity ladder, drawn from his ported ASCII frames:
 * high = fine pixel blocks, 8-bit = chunky half-res blocks, colour/b&w text =
 * the literal frame characters as glyphs. Centred bottom on the hitbox. */
static void draw_munchii_tier(P3Ps1Renderer *renderer, int16_t sx, int16_t sy, int is_jump, uint16_t tier)
{
    const char *anim = is_jump ? "jump" : "walk";
    uint16_t nf = p3_munchii_frame_count(anim);
    uint16_t fi = (uint16_t)((renderer->frame_counter / 6u) % (nf == 0u ? 1u : nf));
    uint8_t r;
    uint8_t g;
    uint8_t b;
    int row;
    int col;

    if (tier == RT_HIGH || tier == RT_8BIT) {
        int cell = (tier == RT_HIGH) ? 3 : 6;
        int step = (tier == RT_HIGH) ? 1 : 2; /* 8-bit samples 2x2 char groups */
        int cols = (P3_MUNCHII_COLS + step - 1) / step;
        int rows_n = (P3_MUNCHII_ROWS + step - 1) / step;
        int ox = sx + MUNCHII_HITBOX_W / 2 - (cols * cell) / 2;
        int oy = sy + MUNCHII_HITBOX_H - rows_n * cell;
        for (row = 0; row < rows_n; row++) {
            for (col = 0; col < cols; col++) {
                char pick = ' ';
                int dy;
                for (dy = 0; dy < step && pick == ' '; dy++) {
                    const char *rs = p3_munchii_row(anim, fi, (uint16_t)(row * step + dy));
                    int dx;
                    for (dx = 0; dx < step; dx++) {
                        int cc = col * step + dx;
                        char ch = (cc < P3_MUNCHII_COLS) ? rs[cc] : ' ';
                        if (ch != '\0' && ch != ' ') {
                            pick = ch;
                            break;
                        }
                    }
                }
                if (pick == ' ') {
                    continue;
                }
                p3_munchii_rgb(pick, &r, &g, &b);
                draw_rect(renderer, (int16_t)(ox + col * cell), (int16_t)(oy + row * cell),
                          (int16_t)cell, (int16_t)cell, rgb15(r, g, b), 2);
            }
        }
    } else {
        int adv = 4;
        int rowh = 6;
        int ox = sx + MUNCHII_HITBOX_W / 2 - (P3_MUNCHII_COLS * adv) / 2;
        int oy = sy + MUNCHII_HITBOX_H - P3_MUNCHII_ROWS * rowh;
        for (row = 0; row < P3_MUNCHII_ROWS; row++) {
            const char *rs = p3_munchii_row(anim, fi, (uint16_t)row);
            for (col = 0; col < P3_MUNCHII_COLS; col++) {
                char ch = rs[col];
                uint16_t color;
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
    }
}

static void draw_prickle(P3Ps1Renderer *renderer, int16_t x, int16_t y, uint16_t tier)
{
    if (tier_is_text(tier)) {
        uint16_t c = (tier == RT_BW_TEXT) ? rgb15(220, 220, 220) : rgb15(210, 110, 190);
        draw_char(renderer, 'X', (int16_t)(x + 2), y, 3, c); /* a hazard reads as X */
        return;
    }
    draw_rect(renderer, (int16_t)(x + 2), (int16_t)(y + 6), 14, 10, tier_shade(tier, 122, 60, 120), 2);
    draw_rect(renderer, x, (int16_t)(y + 3), 4, 4, tier_shade(tier, 198, 90, 178), 1);
    draw_rect(renderer, (int16_t)(x + 7), y, 4, 6, tier_shade(tier, 198, 90, 178), 1);
    draw_rect(renderer, (int16_t)(x + 15), (int16_t)(y + 3), 4, 4, tier_shade(tier, 198, 90, 178), 1);
}

static void draw_steak(P3Ps1Renderer *renderer, int16_t x, int16_t y, uint16_t tier)
{
    if (tier_is_text(tier)) {
        uint16_t c = (tier == RT_BW_TEXT) ? rgb15(220, 220, 220) : rgb15(232, 120, 110);
        draw_char(renderer, '=', (int16_t)(x + 2), (int16_t)(y + 2), 3, c);
        return;
    }
    draw_rect(renderer, x, (int16_t)(y + 4), 18, 10, tier_shade(tier, 236, 214, 196), 2);
    draw_rect(renderer, (int16_t)(x + 4), (int16_t)(y + 6), 10, 6, tier_shade(tier, 188, 64, 52), 1);
}

static void draw_swooper(P3Ps1Renderer *renderer, int16_t x, int16_t y, uint16_t tier)
{
    if (tier_is_text(tier)) {
        uint16_t c = (tier == RT_BW_TEXT) ? rgb15(220, 220, 220) : rgb15(200, 180, 224);
        draw_char(renderer, 'W', (int16_t)(x + 2), (int16_t)(y + 2), 3, c); /* wings */
        return;
    }
    draw_rect(renderer, x, (int16_t)(y + 8), 12, 6, tier_shade(tier, 150, 120, 168), 2);
    draw_rect(renderer, (int16_t)(x + 18), (int16_t)(y + 8), 12, 6, tier_shade(tier, 150, 120, 168), 2);
    draw_rect(renderer, (int16_t)(x + 10), (int16_t)(y + 6), 10, 10, tier_shade(tier, 208, 196, 224), 1);
    draw_rect(renderer, (int16_t)(x + 12), (int16_t)(y + 9), 2, 2, rgb15(20, 16, 24), 0);
    draw_rect(renderer, (int16_t)(x + 17), (int16_t)(y + 9), 2, 2, rgb15(20, 16, 24), 0);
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
    reset_draw_buffer(renderer);
    SetDispMask(1);
}

void p3_ps1_renderer_render(P3Ps1Renderer *renderer, const P3RenderList *list)
{
    P3Ps1DrawBuffer *draw_buffer;
    P3Ps1DrawBuffer *disp_buffer;

    reset_draw_buffer(renderer);
    apply_clear_color(renderer, list);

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
            draw_rect(renderer, command->x, command->y, command->w, command->h, command->color, 1);
            break;
        case P3_RENDER_TEXT:
            draw_text(renderer, command->x, command->y, command->id, command->color);
            break;
        case P3_RENDER_SPRITE:
            draw_sprite(renderer, command);
            break;
        case P3_RENDER_TILE:
            draw_rect(renderer, command->x, command->y, P3_TILE_SIZE, P3_TILE_SIZE, tile_color(command->id, command->flags), 3);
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
