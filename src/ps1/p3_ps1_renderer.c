#include "p3_ps1_renderer.h"

#include "p3_game.h"
#include "p3_munchii_sprite.h"
#include "p3_tv_bezel.h"
#include "generated/p3_ps1_effect_assets.h"
#include "generated/p3_ps1_gameplay_items.h"
#include "generated/p3_ps1_rooftop_assets.h"

#include <stddef.h>
#include <string.h>
#include <psxapi.h>

#define P3_TEXT_SCALE 2
#define P3_TEXT_ADVANCE 8
#define MUNCHII_RAINBOW_STRIPE_SHIFT 2u
#define MUNCHII_RAINBOW_STRIPE_WIDTH (1u << MUNCHII_RAINBOW_STRIPE_SHIFT)
#define MUNCHII_RAINBOW_STRIPE_MASK (MUNCHII_RAINBOW_STRIPE_WIDTH - 1u)

/* Resident 4bpp presentation assets. Coordinates are 16-bit VRAM words; the
 * framebuffers occupy x[0,320), y[0,480). */
#define EFFECT_CLUT_VX 320
#define EFFECT_CLUT_VY 240
#define ITEM_CLUT_VX 320
#define ITEM_CLUT_VY 248
#define ITEM_TEX_VX 576
#define ITEM_TEX_VY 0
#define ROOFTOP_CLUT_VX 320
#define ROOFTOP_CLUT_VY 256
#define ROOFTOP_TEX_VX 608
#define ROOFTOP_TEX_VY 0
#define ROOFTOP_TPAGE_VX 576
#define ROOFTOP_TPAGE_VY 0
#define BEZEL_CLUT_VX 640
#define BEZEL_TEX_VY 0
#define BEZEL_CLUT_VY 256
#define BEZEL_PAGE_COLS 64   /* VRAM cols per 4bpp texture page (256 texels) */

#define OT_EFFECT 0
#define OT_TEXT 1
#define OT_UI 2
#define OT_BEZEL 3

typedef struct EffectVramSlot {
    int16_t image_x;
    int16_t image_y;
    int16_t page_x;
    int16_t page_y;
    uint8_t u;
    uint8_t v;
} EffectVramSlot;

static const int16_t BEZEL_TEX_VX[3] = {640, 768, 896};

/* L1/L2 share one tpage per effect; L3/L4 get one page each. */
static const EffectVramSlot EFFECT_VRAM[P3_PS1_EFFECT_ASSET_KIND_COUNT]
                                          [P3_PS1_EFFECT_ASSET_STYLE_COUNT] = {
    {
        {320,   0, 320,   0, 0,   0},
        {320, 120, 320,   0, 0, 120},
        {448,   0, 448,   0, 0,   0},
        {512,   0, 512,   0, 0,   0},
    },
    {
        {384,   0, 384,   0, 0,   0},
        {384, 120, 384,   0, 0, 120},
        {448, 256, 448, 256, 0,   0},
        {512, 256, 512, 256, 0,   0},
    },
};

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
    buffer->draw.ofs[0] = 0;
    buffer->draw.ofs[1] = 0;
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
    case '.': return "000000000000010";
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
                            OT_TEXT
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

/* Each fidelity tier owns distinct Munchii art. Apply the display-era colour
 * treatment at draw time so the 1950s version stays monochrome and the CRT
 * version keeps the same faded colour language as its world. */
static uint16_t munchii_style_color(uint16_t color, uint16_t tier)
{
    uint8_t r;
    uint8_t g;
    uint8_t b;

    ps1_color(color, &r, &g, &b);
    if (tier == RT_BW_TEXT) {
        uint8_t y = (uint8_t)((r * 30u + g * 59u + b * 11u) / 100u);
        return rgb15(y, y, y);
    }
    if (tier == RT_COLOR_TEXT) {
        return rgb15((uint8_t)(r * 3u / 4u),
                     (uint8_t)(g * 3u / 4u),
                     (uint8_t)(b * 3u / 4u));
    }
    return color;
}

static uint16_t munchii_walk_frame(uint32_t frame_counter)
{
    uint16_t tick = (uint16_t)(frame_counter % 43u);

    /* Match the gait to the 70% horizontal pace while retaining the longer
     * passing poses where the rear legs have the clearest separation. */
    if (tick < 6u) {
        return 0u;
    }
    if (tick < 14u) {
        return 1u;
    }
    if (tick < 21u) {
        return 2u;
    }
    if (tick < 27u) {
        return 3u;
    }
    if (tick < 36u) {
        return 4u;
    }
    return 5u;
}

static uint16_t munchii_outline_color(uint16_t outline_flags,
                                      uint16_t x, uint16_t y)
{
    static const uint16_t rainbow[8] = {
        (uint16_t)((255u >> 3u) | ((70u >> 3u) << 5u) | ((70u >> 3u) << 10u)),
        (uint16_t)((255u >> 3u) | ((160u >> 3u) << 5u) | ((40u >> 3u) << 10u)),
        (uint16_t)((255u >> 3u) | ((235u >> 3u) << 5u) | ((65u >> 3u) << 10u)),
        (uint16_t)((70u >> 3u) | ((235u >> 3u) << 5u) | ((100u >> 3u) << 10u)),
        (uint16_t)((60u >> 3u) | ((220u >> 3u) << 5u) | ((255u >> 3u) << 10u)),
        (uint16_t)((80u >> 3u) | ((110u >> 3u) << 5u) | ((255u >> 3u) << 10u)),
        (uint16_t)((180u >> 3u) | ((90u >> 3u) << 5u) | ((255u >> 3u) << 10u)),
        (uint16_t)((255u >> 3u) | ((80u >> 3u) << 5u) | ((190u >> 3u) << 10u)),
    };
    uint16_t phase;
    uint16_t stripe;

    if ((outline_flags & P3_RENDER_SPRITE_MUNCHII_OUTLINE_MASK) !=
            P3_RENDER_SPRITE_MUNCHII_OUTLINE_RAINBOW) {
        return rgb15(255, 255, 255);
    }
    phase = (uint16_t)(
        (outline_flags & P3_RENDER_SPRITE_MUNCHII_OUTLINE_PHASE_MASK) >>
        P3_RENDER_SPRITE_MUNCHII_OUTLINE_PHASE_SHIFT
    );
    stripe = (uint16_t)((x + y) >> MUNCHII_RAINBOW_STRIPE_SHIFT);
    return rainbow[(phase + stripe) & 7u];
}

static void draw_munchii_tier(P3Ps1Renderer *renderer, int16_t sx, int16_t sy,
                              int is_jump, uint16_t tier,
                              uint16_t outline_flags)
{
    const P3MunchiiStyle *style;
    const P3MunchiiSprFrame *frames;
    const P3MunchiiSprFrame *frame;
    uint16_t count;
    uint16_t index;
    uint16_t outline_mode;
    uint16_t run;
    int ox;
    int oy;

    if (tier >= P3_MUNCHII_STYLE_COUNT) {
        tier = P3_MUNCHII_STYLE_REAL;
    }
    style = &P3_MUNCHII_STYLES[tier];
    frames = is_jump ? style->jump : style->walk;
    count = is_jump ? style->jump_count : style->walk_count;
    /* Every style shares one clock so a fidelity switch keeps the same phase. */
    if (!is_jump && count == 6u) {
        index = munchii_walk_frame(renderer->frame_counter);
    } else {
        index = (uint16_t)((renderer->frame_counter / 5u) %
                           (count == 0u ? 1u : count));
    }
    frame = &frames[index];
    ox = sx + MUNCHII_HITBOX_W / 2 - frame->anchor_x;
    oy = sy + MUNCHII_HITBOX_H - frame->anchor_y;

    outline_mode = (uint16_t)(
        outline_flags & P3_RENDER_SPRITE_MUNCHII_OUTLINE_MASK
    );
    if (outline_mode != P3_RENDER_SPRITE_MUNCHII_OUTLINE_NONE) {
        for (run = 0u; run < frame->outline_run_count; run++) {
            const P3MunchiiRun *item = &frame->outline_runs[run];

            if (outline_mode == P3_RENDER_SPRITE_MUNCHII_OUTLINE_RAINBOW) {
                uint16_t offset = 0u;

                /* RLE follows scanlines, so a long contour can otherwise
                 * become one solid neon bar. Split only at the stable
                 * four-pixel diagonal color-band boundaries. */
                while (offset < item->len) {
                    uint16_t remaining = (uint16_t)(item->len - offset);
                    uint16_t stripe_offset = (uint16_t)(
                        ((uint16_t)item->x + item->y + offset) &
                        MUNCHII_RAINBOW_STRIPE_MASK
                    );
                    uint16_t segment = (uint16_t)(
                        MUNCHII_RAINBOW_STRIPE_WIDTH - stripe_offset
                    );

                    if (segment > remaining) {
                        segment = remaining;
                    }
                    draw_rect(
                        renderer,
                        (int16_t)(ox - 1 + item->x + offset),
                        (int16_t)(oy - 1 + item->y),
                        (int16_t)segment,
                        1,
                        munchii_outline_color(
                            outline_flags,
                            (uint16_t)(item->x + offset),
                            item->y
                        ),
                        7
                    );
                    offset = (uint16_t)(offset + segment);
                }
            } else {
                draw_rect(
                    renderer,
                    (int16_t)(ox - 1 + item->x),
                    (int16_t)(oy - 1 + item->y),
                    (int16_t)item->len,
                    1,
                    munchii_outline_color(outline_flags, item->x, item->y),
                    7
                );
            }
        }
    }

    for (run = 0u; run < frame->run_count; run++) {
        const P3MunchiiRun *item = &frame->runs[run];
        draw_rect(renderer, (int16_t)(ox + item->x), (int16_t)(oy + item->y),
                  (int16_t)item->len, 1,
                  munchii_style_color(style->palette[item->color], tier), 6);
    }
}

static void draw_gameplay_item(P3Ps1Renderer *renderer, int16_t x, int16_t y,
                               uint16_t tier, uint16_t kind)
{
    POLY_FT4 *quad;
    uint8_t u;
    uint8_t v;

    if (tier >= P3_PS1_ITEM_STYLE_COUNT) {
        tier = P3_PS1_ITEM_STYLE_COUNT - 1u;
    }
    if (kind >= P3_PS1_ITEM_KIND_COUNT) {
        return;
    }

    /* The gameplay collision box is 12x14. Center the larger resident cell on
     * that unchanged box and keep both bottoms aligned to the roof. */
    x = (int16_t)(x - 4);
    y = (int16_t)(y - 2);

    quad = (POLY_FT4 *)alloc_prim(renderer, 5, sizeof(POLY_FT4));
    if (quad == 0) {
        return;
    }

    u = (uint8_t)(tier * P3_PS1_ITEM_CELL_W);
    v = (uint8_t)(kind * P3_PS1_ITEM_CELL_H);
    setPolyFT4(quad);
    setRGB0(quad, 128, 128, 128);
    setXY4(quad,
           x, y,
           x + P3_PS1_ITEM_CELL_W, y,
           x, y + P3_PS1_ITEM_CELL_H,
           x + P3_PS1_ITEM_CELL_W, y + P3_PS1_ITEM_CELL_H);
    setUV4(quad,
           u, v,
           u + P3_PS1_ITEM_CELL_W - 1u, v,
           u, v + P3_PS1_ITEM_CELL_H - 1u,
           u + P3_PS1_ITEM_CELL_W - 1u,
           v + P3_PS1_ITEM_CELL_H - 1u);
    quad->tpage = (uint16_t)getTPage(0, 0, ITEM_TEX_VX, ITEM_TEX_VY);
    quad->clut = (uint16_t)getClut(
        ITEM_CLUT_VX, ITEM_CLUT_VY + kind * P3_PS1_ITEM_STYLE_COUNT + tier
    );
}

static void draw_rooftop_tile(P3Ps1Renderer *renderer, int16_t x, int16_t y,
                              uint16_t style, uint16_t tile)
{
    const uint8_t *uv;
    POLY_FT4 *quad;

    if (style >= P3_PS1_ROOFTOP_STYLE_COUNT ||
            tile >= P3_PS1_ROOFTOP_TILE_COUNT) {
        return;
    }
    quad = (POLY_FT4 *)alloc_prim(renderer, 8, sizeof(POLY_FT4));
    if (quad == 0) {
        return;
    }
    uv = P3_PS1_ROOFTOP_UV[style][tile];
    setPolyFT4(quad);
    setRGB0(quad, 128, 128, 128);
    setXY4(quad,
           x, y,
           x + P3_PS1_ROOFTOP_TILE_W, y,
           x, y + P3_PS1_ROOFTOP_TILE_H,
           x + P3_PS1_ROOFTOP_TILE_W, y + P3_PS1_ROOFTOP_TILE_H);
    setUV4(quad,
           uv[0], uv[1],
           uv[0] + P3_PS1_ROOFTOP_TILE_W - 1u, uv[1],
           uv[0], uv[1] + P3_PS1_ROOFTOP_TILE_H - 1u,
           uv[0] + P3_PS1_ROOFTOP_TILE_W - 1u,
           uv[1] + P3_PS1_ROOFTOP_TILE_H - 1u);
    quad->tpage = (uint16_t)getTPage(
        0, 0, ROOFTOP_TPAGE_VX, ROOFTOP_TPAGE_VY
    );
    quad->clut = (uint16_t)getClut(ROOFTOP_CLUT_VX,
                                    ROOFTOP_CLUT_VY + style);
}

static void draw_building_column(P3Ps1Renderer *renderer,
                                 const P3RenderCommand *command)
{
    uint16_t style = command->flags & P3_RENDER_BUILDING_FIDELITY_MASK;
    uint16_t pattern_column = command->color;
    uint16_t roof_tile;
    int16_t offset;

    if ((command->flags & P3_RENDER_BUILDING_EDGE_LEFT) != 0u &&
            (command->flags & P3_RENDER_BUILDING_EDGE_RIGHT) != 0u) {
        roof_tile = (pattern_column & 1u) != 0u
            ? P3_PS1_ROOFTOP_LEFT_ROOF : P3_PS1_ROOFTOP_RIGHT_ROOF;
    } else if ((command->flags & P3_RENDER_BUILDING_EDGE_LEFT) != 0u) {
        roof_tile = P3_PS1_ROOFTOP_LEFT_ROOF;
    } else if ((command->flags & P3_RENDER_BUILDING_EDGE_RIGHT) != 0u) {
        roof_tile = P3_PS1_ROOFTOP_RIGHT_ROOF;
    } else {
        roof_tile = (pattern_column & 1u) != 0u
            ? P3_PS1_ROOFTOP_ROOF_A : P3_PS1_ROOFTOP_ROOF_B;
    }
    draw_rooftop_tile(renderer, command->x, command->y, style, roof_tile);

    for (offset = P3_PS1_ROOFTOP_TILE_H; offset < command->h;
         offset = (int16_t)(offset + P3_PS1_ROOFTOP_TILE_H)) {
        uint16_t row = (uint16_t)(offset / P3_PS1_ROOFTOP_TILE_H);
        uint16_t bay = (uint16_t)(pattern_column % 5u);
        uint16_t facade_tile;
        if (bay == 1u || bay == 3u) {
            facade_tile = P3_PS1_ROOFTOP_WINDOW;
        } else if (bay == 4u && (row % 3u) == 1u) {
            facade_tile = P3_PS1_ROOFTOP_SERVICE;
        } else {
            /* Alternate material once per complete five-column facade bay. */
            facade_tile = ((pattern_column / 5u) & 1u) != 0u
                ? P3_PS1_ROOFTOP_FACADE_B : P3_PS1_ROOFTOP_FACADE_A;
        }
        draw_rooftop_tile(renderer, command->x,
                          (int16_t)(command->y + offset), style, facade_tile);
    }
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

/* Gameplay items, takeover cards, and cabinets are resident boot textures;
 * fidelity switches only select texture coordinates and never upload here. */
static void draw_sprite(P3Ps1Renderer *renderer, const P3RenderCommand *command)
{
    uint16_t tier = command->flags & P3_RENDER_SPRITE_FIDELITY_MASK;
    uint16_t munchii_outline = command->flags &
        (P3_RENDER_SPRITE_MUNCHII_OUTLINE_MASK |
         P3_RENDER_SPRITE_MUNCHII_OUTLINE_PHASE_MASK);

    if (strcmp(command->id, "munchii") == 0) {
        draw_munchii_tier(renderer, command->x, command->y, 0, tier, munchii_outline);
    } else if (strcmp(command->id, "munchii_jump") == 0) {
        draw_munchii_tier(renderer, command->x, command->y, 1, tier, munchii_outline);
    } else if (strcmp(command->id, "prickle") == 0) {
        draw_gameplay_item(renderer, command->x, command->y, tier,
                           P3_PS1_ITEM_HAZARD);
    } else if (strcmp(command->id, "steak") == 0) {
        draw_gameplay_item(renderer, command->x, command->y, tier,
                           P3_PS1_ITEM_TREAT);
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

static void load_image_sync(int16_t x, int16_t y, int16_t w, int16_t h,
                            const uint16_t *data)
{
    RECT rect;
    rect.x = x;
    rect.y = y;
    rect.w = w;
    rect.h = h;
    LoadImage(&rect, (const uint32_t *)data);
    DrawSync(0);
}

static void upload_resident_presentation_assets(void)
{
    uint16_t effect;
    uint16_t style;

    DrawSync(0);
    for (effect = 0u; effect < P3_PS1_EFFECT_ASSET_KIND_COUNT; effect++) {
        for (style = 0u; style < P3_PS1_EFFECT_ASSET_STYLE_COUNT; style++) {
            const P3Ps1EffectAsset *asset = &P3_PS1_EFFECT_ASSETS[effect][style];
            const EffectVramSlot *slot = &EFFECT_VRAM[effect][style];
            load_image_sync(slot->image_x, slot->image_y,
                            (int16_t)(asset->width / 4u), (int16_t)asset->height,
                            asset->words);
            load_image_sync(EFFECT_CLUT_VX,
                            (int16_t)(EFFECT_CLUT_VY + effect * 4u + style),
                            16, 1, asset->clut);
        }
    }

    load_image_sync(ITEM_TEX_VX, ITEM_TEX_VY,
                    P3_PS1_ITEM_ATLAS_W / 4, P3_PS1_ITEM_ATLAS_H,
                    P3_PS1_ITEM_ATLAS_WORDS);
    for (effect = 0u; effect < P3_PS1_ITEM_KIND_COUNT; effect++) {
        for (style = 0u; style < P3_PS1_ITEM_STYLE_COUNT; style++) {
            load_image_sync(
                ITEM_CLUT_VX,
                (int16_t)(ITEM_CLUT_VY +
                          effect * P3_PS1_ITEM_STYLE_COUNT + style),
                16, 1, P3_PS1_ITEM_CLUTS[effect][style]
            );
        }
    }

    load_image_sync(ROOFTOP_TEX_VX, ROOFTOP_TEX_VY,
                    P3_PS1_ROOFTOP_ATLAS_W / 4,
                    P3_PS1_ROOFTOP_ATLAS_H,
                    P3_PS1_ROOFTOP_ATLAS_WORDS);
    for (style = 0u; style < P3_PS1_ROOFTOP_STYLE_COUNT; style++) {
        load_image_sync(ROOFTOP_CLUT_VX,
                        (int16_t)(ROOFTOP_CLUT_VY + style),
                        16, 1, P3_PS1_ROOFTOP_CLUTS[style]);
    }

    for (style = 0u; style < 3u; style++) {
        load_image_sync(BEZEL_TEX_VX[style], BEZEL_TEX_VY,
                        P3_TV_BEZEL_TEX_W / 4, P3_TV_BEZEL_TEX_H,
                        P3_TV_BEZEL_TEX[style]);
    }
    load_image_sync(BEZEL_CLUT_VX, BEZEL_CLUT_VY, 16, 1, P3_TV_BEZEL_CLUT);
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
    upload_resident_presentation_assets();
    SetDispMask(1);
}

/* Draw the period bezel as two textured quads (split at the 256-texel 4bpp page
 * edge), behind HUD text but in front of the world. CLUT index 0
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
        int tpx = BEZEL_TEX_VX[tier] + (half ? BEZEL_PAGE_COLS : 0);
        int umax = sx1 - sx0 - 1;
        int vmax = P3_TV_BEZEL_TEX_H - 1;
        POLY_FT4 *q = (POLY_FT4 *)alloc_prim(renderer, OT_BEZEL, sizeof(POLY_FT4));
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

static void effect_transform(uint16_t kind, uint16_t age, int *scale,
                             int16_t *shake_x, int16_t *shake_y)
{
    static const int8_t oops_shake[15][2] = {
        {-3, 2}, {3, -2}, {-3, 2}, {3, -1}, {-2, 1},
        {2, -1}, {-2, 1}, {2, -1}, {-1, 1}, {1, -1},
        {-1, 0}, {1, 0}, {-1, 0}, {1, 0}, {0, 0},
    };
    static const int8_t good_shake[10][2] = {
        {0, -2}, {-1, 1}, {1, -1}, {-1, 1}, {1, -1},
        {-1, 0}, {1, 0}, {0, -1}, {0, 1}, {0, 0},
    };

    *scale = 100;
    *shake_x = 0;
    *shake_y = 0;
    if (kind == P3_RENDER_EFFECT_OOPS) {
        static const uint8_t zoom[15] = {
            38u, 44u, 52u, 62u, 74u, 88u, 104u, 121u,
            136u, 129u, 119u, 111u, 105u, 101u, 100u,
        };
        if (age < 15u) {
            *scale = zoom[age];
        }
        if (age < 15u) {
            *shake_x = oops_shake[age][0];
            *shake_y = oops_shake[age][1];
        }
    } else if (kind == P3_RENDER_EFFECT_GOOD_BOY) {
        static const uint8_t zoom[13] = {
            40u, 47u, 56u, 67u, 80u, 95u, 111u,
            124u, 119u, 112u, 106u, 102u, 100u,
        };
        if (age < 13u) {
            *scale = zoom[age];
        }
        if (age < 10u) {
            *shake_x = good_shake[age][0];
            *shake_y = good_shake[age][1];
        }
    }
}

static const P3RenderCommand *find_takeover(const P3RenderList *list)
{
    uint32_t i;

    for (i = 0u; i < list->count; i++) {
        const P3RenderCommand *command = &list->commands[i];
        if (command->type == P3_RENDER_EFFECT) {
            return command;
        }
    }
    return 0;
}

static void draw_takeover(P3Ps1Renderer *renderer, const P3RenderCommand *command)
{
    uint16_t kind = command->color;
    uint16_t style = command->flags;
    uint16_t asset_kind;
    const P3Ps1EffectAsset *asset;
    const EffectVramSlot *slot;
    POLY_FT4 *quad;
    int scale;
    int16_t shake_x;
    int16_t shake_y;
    int width;
    int height;
    int x;
    int y;
    int clut;
    int tpage;

    if (kind == P3_RENDER_EFFECT_OOPS) {
        asset_kind = P3_PS1_EFFECT_ASSET_OOPS;
    } else if (kind == P3_RENDER_EFFECT_GOOD_BOY) {
        asset_kind = P3_PS1_EFFECT_ASSET_GOOD_BOY;
    } else {
        return;
    }
    if (style >= P3_PS1_EFFECT_ASSET_STYLE_COUNT) {
        style = P3_PS1_EFFECT_ASSET_STYLE_COUNT - 1u;
    }

    asset = &P3_PS1_EFFECT_ASSETS[asset_kind][style];
    slot = &EFFECT_VRAM[asset_kind][style];
    effect_transform(kind, (uint16_t)command->x, &scale, &shake_x, &shake_y);
    width = P3_PS1_SCREEN_W * scale / 100;
    height = P3_PS1_SCREEN_H * scale / 100;
    x = (P3_PS1_SCREEN_W - width) / 2 + shake_x;
    y = (P3_PS1_SCREEN_H - height) / 2 + shake_y;

    quad = (POLY_FT4 *)alloc_prim(renderer, OT_EFFECT, sizeof(POLY_FT4));
    if (quad == 0) {
        return;
    }
    clut = getClut(EFFECT_CLUT_VX,
                   EFFECT_CLUT_VY + asset_kind * 4u + style);
    tpage = getTPage(0, 0, slot->page_x, slot->page_y);
    setPolyFT4(quad);
    setRGB0(quad, 128, 128, 128);
    setXY4(quad, x, y, x + width, y, x, y + height, x + width, y + height);
    setUV4(quad,
           slot->u, slot->v,
           slot->u + asset->width - 1u, slot->v,
           slot->u, slot->v + asset->height - 1u,
           slot->u + asset->width - 1u, slot->v + asset->height - 1u);
    quad->tpage = (uint16_t)tpage;
    quad->clut = (uint16_t)clut;
}

void p3_ps1_renderer_render(P3Ps1Renderer *renderer, const P3RenderList *list)
{
    P3Ps1DrawBuffer *draw_buffer;
    P3Ps1DrawBuffer *disp_buffer;
    const P3RenderCommand *takeover;

    reset_draw_buffer(renderer);
    apply_clear_color(renderer, list);
    takeover = find_takeover(list);

    /* Surface a prim-buffer overflow (HARDWARE_HARDENING.md: a
     * dropped-primitive frame must not be invisible). Keep diagnostics out of
     * the presentation overlay itself. */
    if (renderer->last_overflowed != 0u && takeover == 0) {
        draw_rect(renderer, 2, 2, 5, 5, rgb15(255, 0, 0), 0);
    }

    for (uint32_t i = 0u; i < list->count; i++) {
        const P3RenderCommand *command = &list->commands[i];
        switch (command->type) {
        case P3_RENDER_CLEAR:
            break;
        case P3_RENDER_RECT:
            /* Layered by flags: UI (menus/HUD) in front of the world,
             * backdrop behind it, and everything else on the floor. */
            {
                int z = 7; /* world floor */
                if ((command->flags & (uint16_t)P3_RENDER_LAYER_UI) != 0u) {
                    z = OT_UI;
                } else if ((command->flags &
                            (uint16_t)P3_RENDER_LAYER_BACKDROP) != 0u) {
                    z = 9;
                }
                draw_rect(renderer, command->x, command->y,
                          command->w, command->h, command->color, z);
            }
            break;
        case P3_RENDER_TEXT:
            draw_text(renderer, command->x, command->y,
                      command->id, command->color);
            break;
        case P3_RENDER_SPRITE:
            draw_sprite(renderer, command);
            break;
        case P3_RENDER_TILE:
            draw_rect(renderer, command->x, command->y,
                      P3_TILE_SIZE, P3_TILE_SIZE,
                      tile_color(command->id, command->flags), 8);
            break;
        case P3_RENDER_BUILDING_COLUMN:
            draw_building_column(renderer, command);
            break;
        case P3_RENDER_BEZEL:
            draw_bezel_tier(renderer, (uint8_t)command->flags);
            break;
        case P3_RENDER_EFFECT:
            draw_takeover(renderer, command);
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
    if (takeover == 0) {
        renderer->frame_counter++;
    }
}
