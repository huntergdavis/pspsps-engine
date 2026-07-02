#ifndef P3_RENDER_H
#define P3_RENDER_H

#include <stdint.h>

#define P3_RENDER_CAPACITY 512u
#define P3_RENDER_ID_LEN 31u

typedef enum P3RenderCommandType {
    P3_RENDER_CLEAR = 0,
    P3_RENDER_RECT,
    P3_RENDER_TEXT,
    P3_RENDER_SPRITE,
    P3_RENDER_TILE
} P3RenderCommandType;

typedef struct P3RenderCommand {
    P3RenderCommandType type;
    int16_t x;
    int16_t y;
    int16_t w;
    int16_t h;
    uint16_t color;
    uint16_t flags;
    char id[P3_RENDER_ID_LEN + 1u];
} P3RenderCommand;

typedef struct P3RenderList {
    uint32_t count;
    uint32_t overflowed;
    P3RenderCommand commands[P3_RENDER_CAPACITY];
} P3RenderList;

void p3_render_list_init(P3RenderList *list);
int p3_render_push_clear(P3RenderList *list, uint16_t color);
int p3_render_push_rect(P3RenderList *list, int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color);
int p3_render_push_text(P3RenderList *list, int16_t x, int16_t y, const char *text, uint16_t color);
int p3_render_push_sprite(P3RenderList *list, int16_t x, int16_t y, const char *sprite_id, uint16_t flags);
int p3_render_push_tile(P3RenderList *list, int16_t x, int16_t y, const char *tile_id, uint16_t flags);
uint32_t p3_render_list_hash(const P3RenderList *list);

#endif

