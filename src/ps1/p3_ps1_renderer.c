#include "p3_ps1_renderer.h"

#include "p3_game.h"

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

static void draw_sprite_texture_page(P3Ps1Renderer *renderer)
{
    DR_TPAGE *tpage = (DR_TPAGE *)alloc_prim(renderer, P3_PS1_OT_LENGTH - 1, sizeof(DR_TPAGE));
    if (tpage == 0) {
        return;
    }
    setDrawTPage(
        tpage,
        0,
        1,
        getTPage(0, 0, P3_PS1_SPRITE_TEXTURE_X, P3_PS1_SPRITE_TEXTURE_Y)
    );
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

static uint16_t tiered_color(const char *id, uint16_t flags, uint16_t indexed, uint16_t mono, uint16_t glyph)
{
    (void)id;
    if (flags == (uint16_t)P3_FIDELITY_GLYPH) {
        return glyph;
    }
    if (flags == (uint16_t)P3_FIDELITY_MONO) {
        return mono;
    }
    return indexed;
}

static uint16_t tile_color(const char *id, uint16_t flags)
{
    if (strcmp(id, "brick") == 0) {
        return tiered_color(id, flags, rgb15(176, 74, 54), rgb15(128, 128, 128), rgb15(96, 96, 96));
    }
    if (strcmp(id, "crumble") == 0) {
        return tiered_color(id, flags, rgb15(196, 162, 72), rgb15(160, 160, 160), rgb15(112, 112, 112));
    }
    if (strcmp(id, "pipe") == 0) {
        return tiered_color(id, flags, rgb15(66, 156, 88), rgb15(132, 132, 132), rgb15(96, 96, 96));
    }
    return tiered_color(id, flags, rgb15(82, 160, 76), rgb15(144, 144, 144), rgb15(104, 104, 104));
}

static void draw_munchii(P3Ps1Renderer *renderer, int16_t x, int16_t y, uint16_t flags)
{
    uint16_t fur = tiered_color("munchii", flags, rgb15(156, 102, 58), rgb15(148, 148, 148), rgb15(116, 116, 116));
    uint16_t white = tiered_color("munchii", flags, rgb15(238, 230, 214), rgb15(220, 220, 220), rgb15(180, 180, 180));
    uint16_t dark = rgb15(24, 20, 18);

    draw_rect(renderer, (int16_t)(x + 2), (int16_t)(y + 13), 30, 10, fur, 2);
    draw_rect(renderer, (int16_t)(x + 28), (int16_t)(y + 7), 12, 12, fur, 2);
    draw_rect(renderer, (int16_t)(x + 32), (int16_t)(y + 12), 9, 5, white, 1);
    draw_rect(renderer, (int16_t)(x + 34), (int16_t)(y + 9), 2, 2, dark, 1);
    draw_rect(renderer, (int16_t)(x + 40), (int16_t)(y + 14), 3, 3, dark, 1);
    draw_rect(renderer, x, (int16_t)(y + 10), 8, 3, fur, 2);
    draw_rect(renderer, (int16_t)(x + 8), (int16_t)(y + 22), 4, 5, dark, 1);
    draw_rect(renderer, (int16_t)(x + 24), (int16_t)(y + 22), 4, 5, dark, 1);
}

static void draw_prickle(P3Ps1Renderer *renderer, int16_t x, int16_t y, uint16_t flags)
{
    uint16_t body = tiered_color("prickle", flags, rgb15(122, 60, 120), rgb15(128, 128, 128), rgb15(96, 96, 96));
    uint16_t spike = tiered_color("prickle", flags, rgb15(198, 90, 178), rgb15(180, 180, 180), rgb15(144, 144, 144));
    draw_rect(renderer, (int16_t)(x + 2), (int16_t)(y + 6), 14, 10, body, 2);
    draw_rect(renderer, x, (int16_t)(y + 3), 4, 4, spike, 1);
    draw_rect(renderer, (int16_t)(x + 7), y, 4, 6, spike, 1);
    draw_rect(renderer, (int16_t)(x + 15), (int16_t)(y + 3), 4, 4, spike, 1);
}

static void draw_steak(P3Ps1Renderer *renderer, int16_t x, int16_t y, uint16_t flags)
{
    uint16_t meat = tiered_color("steak", flags, rgb15(188, 64, 52), rgb15(132, 132, 132), rgb15(104, 104, 104));
    uint16_t fat = tiered_color("steak", flags, rgb15(236, 214, 196), rgb15(220, 220, 220), rgb15(172, 172, 172));
    draw_rect(renderer, x, (int16_t)(y + 4), 18, 10, fat, 2);
    draw_rect(renderer, (int16_t)(x + 4), (int16_t)(y + 6), 10, 6, meat, 1);
}

static void draw_swooper(P3Ps1Renderer *renderer, int16_t x, int16_t y, uint16_t flags)
{
    uint16_t wing = tiered_color("swooper", flags, rgb15(150, 120, 168), rgb15(144, 144, 144), rgb15(112, 112, 112));
    uint16_t pale = tiered_color("swooper", flags, rgb15(208, 196, 224), rgb15(200, 200, 200), rgb15(156, 156, 156));
    uint16_t dark = rgb15(20, 16, 24);
    draw_rect(renderer, x, (int16_t)(y + 8), 12, 6, wing, 2);
    draw_rect(renderer, (int16_t)(x + 18), (int16_t)(y + 8), 12, 6, wing, 2);
    draw_rect(renderer, (int16_t)(x + 10), (int16_t)(y + 6), 10, 10, pale, 1);
    draw_rect(renderer, (int16_t)(x + 12), (int16_t)(y + 9), 2, 2, dark, 0);
    draw_rect(renderer, (int16_t)(x + 17), (int16_t)(y + 9), 2, 2, dark, 0);
}

static int draw_textured_sprite(P3Ps1Renderer *renderer, const P3RenderCommand *command)
{
    const P3Ps1SpriteAsset *asset;
    const P3Ps1SpriteFrame *frame;
    SPRT *sprite;

    if (command->flags != (uint16_t)P3_FIDELITY_INDEXED) {
        return 0;
    }

    asset = p3_ps1_assets_find_sprite(renderer->assets, command->id);
    if (asset == 0) {
        return 0;
    }

    frame = p3_ps1_assets_sprite_frame(renderer->assets, asset, (uint16_t)(renderer->frame_counter / 8u));
    if (frame == 0) {
        return 0;
    }

    sprite = (SPRT *)alloc_prim(renderer, 2, sizeof(SPRT));
    if (sprite == 0) {
        return 1;
    }

    setSprt(sprite);
    setXY0(sprite, command->x, command->y);
    setWH(sprite, frame->w, frame->h);
    setUV0(sprite, frame->u, frame->v);
    setClut(sprite, asset->clut_x, asset->clut_y);
    setRGB0(sprite, 128, 128, 128);
    return 1;
}

static void draw_sprite(P3Ps1Renderer *renderer, const P3RenderCommand *command)
{
    if (draw_textured_sprite(renderer, command)) {
        return;
    }

    if (strcmp(command->id, "munchii") == 0) {
        draw_munchii(renderer, command->x, command->y, command->flags);
    } else if (strcmp(command->id, "prickle") == 0) {
        draw_prickle(renderer, command->x, command->y, command->flags);
    } else if (strcmp(command->id, "steak") == 0) {
        draw_steak(renderer, command->x, command->y, command->flags);
    } else if (strcmp(command->id, "swooper") == 0) {
        draw_swooper(renderer, command->x, command->y, command->flags);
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

static int render_list_uses_textured_sprites(const P3Ps1Renderer *renderer, const P3RenderList *list)
{
    if (renderer->assets == 0 || renderer->assets->sprites_uploaded == 0u) {
        return 0;
    }

    for (uint32_t i = 0u; i < list->count; i++) {
        const P3RenderCommand *command = &list->commands[i];
        if (
            command->type == P3_RENDER_SPRITE &&
            command->flags == (uint16_t)P3_FIDELITY_INDEXED &&
            p3_ps1_assets_find_sprite(renderer->assets, command->id) != 0
        ) {
            return 1;
        }
    }

    return 0;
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
    if (render_list_uses_textured_sprites(renderer, list)) {
        draw_sprite_texture_page(renderer);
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

    renderer->active_buffer ^= 1;
    renderer->frame_counter++;
}
