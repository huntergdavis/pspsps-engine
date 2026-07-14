#include "p3_render.h"

#include <string.h>

static void copy_id(char out[P3_RENDER_ID_LEN + 1u], const char *id)
{
    uint32_t i;
    for (i = 0u; i < P3_RENDER_ID_LEN; i++) {
        if (id == 0 || id[i] == '\0') {
            break;
        }
        out[i] = id[i];
    }
    out[i] = '\0';
    for (i++; i <= P3_RENDER_ID_LEN; i++) {
        out[i] = '\0';
    }
}

static int push(P3RenderList *list, const P3RenderCommand *command)
{
    if (list->count >= P3_RENDER_CAPACITY) {
        list->overflowed = 1u;
        return 0;
    }
    list->commands[list->count++] = *command;
    return 1;
}

static uint32_t hash_byte(uint32_t hash, uint8_t byte)
{
    hash ^= byte;
    hash *= 16777619u;
    return hash;
}

static uint32_t hash_u16(uint32_t hash, uint16_t value)
{
    hash = hash_byte(hash, (uint8_t)(value & 0xFFu));
    hash = hash_byte(hash, (uint8_t)((value >> 8u) & 0xFFu));
    return hash;
}

static uint32_t hash_u32(uint32_t hash, uint32_t value)
{
    hash = hash_u16(hash, (uint16_t)(value & 0xFFFFu));
    hash = hash_u16(hash, (uint16_t)((value >> 16u) & 0xFFFFu));
    return hash;
}

void p3_render_list_init(P3RenderList *list)
{
    memset(list, 0, sizeof(*list));
}

int p3_render_push_clear(P3RenderList *list, uint16_t color)
{
    P3RenderCommand command;
    memset(&command, 0, sizeof(command));
    command.type = P3_RENDER_CLEAR;
    command.color = color;
    return push(list, &command);
}

int p3_render_push_rect(P3RenderList *list, int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color)
{
    P3RenderCommand command;
    memset(&command, 0, sizeof(command));
    command.type = P3_RENDER_RECT;
    command.x = x;
    command.y = y;
    command.w = w;
    command.h = h;
    command.color = color;
    return push(list, &command);
}

int p3_render_push_rect_ui(P3RenderList *list, int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color)
{
    P3RenderCommand command;
    memset(&command, 0, sizeof(command));
    command.type = P3_RENDER_RECT;
    command.x = x;
    command.y = y;
    command.w = w;
    command.h = h;
    command.color = color;
    command.flags = (uint16_t)P3_RENDER_LAYER_UI;
    return push(list, &command);
}

int p3_render_push_rect_bg(P3RenderList *list, int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color)
{
    P3RenderCommand command;
    memset(&command, 0, sizeof(command));
    command.type = P3_RENDER_RECT;
    command.x = x;
    command.y = y;
    command.w = w;
    command.h = h;
    command.color = color;
    command.flags = (uint16_t)P3_RENDER_LAYER_BACKDROP;
    return push(list, &command);
}

int p3_render_push_text(P3RenderList *list, int16_t x, int16_t y, const char *text, uint16_t color)
{
    P3RenderCommand command;
    memset(&command, 0, sizeof(command));
    command.type = P3_RENDER_TEXT;
    command.x = x;
    command.y = y;
    command.color = color;
    copy_id(command.id, text);
    return push(list, &command);
}

int p3_render_push_sprite(P3RenderList *list, int16_t x, int16_t y, const char *sprite_id, uint16_t flags)
{
    P3RenderCommand command;
    memset(&command, 0, sizeof(command));
    command.type = P3_RENDER_SPRITE;
    command.x = x;
    command.y = y;
    command.flags = flags;
    copy_id(command.id, sprite_id);
    return push(list, &command);
}

int p3_render_push_tile(P3RenderList *list, int16_t x, int16_t y, const char *tile_id, uint16_t flags)
{
    P3RenderCommand command;
    memset(&command, 0, sizeof(command));
    command.type = P3_RENDER_TILE;
    command.x = x;
    command.y = y;
    command.flags = flags;
    copy_id(command.id, tile_id);
    return push(list, &command);
}

int p3_render_push_building_column(P3RenderList *list, int16_t x, int16_t y,
                                   int16_t height, uint16_t pattern_column,
                                   uint16_t flags)
{
    P3RenderCommand command;
    memset(&command, 0, sizeof(command));
    command.type = P3_RENDER_BUILDING_COLUMN;
    command.x = x;
    command.y = y;
    command.h = height;
    command.color = pattern_column;
    command.flags = flags;
    return push(list, &command);
}

int p3_render_push_bezel(P3RenderList *list, uint16_t tier)
{
    P3RenderCommand command;
    memset(&command, 0, sizeof(command));
    command.type = P3_RENDER_BEZEL;
    command.flags = tier;
    return push(list, &command);
}

int p3_render_push_effect(P3RenderList *list, P3RenderEffectKind kind,
                          uint16_t style, uint16_t age, uint16_t duration)
{
    P3RenderCommand command;
    memset(&command, 0, sizeof(command));
    command.type = P3_RENDER_EFFECT;
    command.x = (int16_t)age;
    command.y = (int16_t)duration;
    command.color = (uint16_t)kind;
    command.flags = style;
    return push(list, &command);
}

uint32_t p3_render_list_hash(const P3RenderList *list)
{
    uint32_t hash = 2166136261u;
    hash = hash_u32(hash, list->count);
    hash = hash_u32(hash, list->overflowed);
    for (uint32_t i = 0u; i < list->count; i++) {
        const P3RenderCommand *command = &list->commands[i];
        hash = hash_u32(hash, (uint32_t)command->type);
        hash = hash_u16(hash, (uint16_t)command->x);
        hash = hash_u16(hash, (uint16_t)command->y);
        hash = hash_u16(hash, (uint16_t)command->w);
        hash = hash_u16(hash, (uint16_t)command->h);
        hash = hash_u16(hash, command->color);
        hash = hash_u16(hash, command->flags);
        for (uint32_t j = 0u; j <= P3_RENDER_ID_LEN; j++) {
            hash = hash_byte(hash, (uint8_t)command->id[j]);
        }
    }
    return hash;
}
