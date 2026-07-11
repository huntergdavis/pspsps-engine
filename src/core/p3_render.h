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
    P3_RENDER_TILE,
    P3_RENDER_BEZEL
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

/* RECT layer hints carried in a command's `flags` (RECT flags are otherwise
 * unused): default rects are the world/floor layer; UI rects draw in front of
 * the world (menus, HUD pips), backdrop rects behind it (parallax skyline). */
#define P3_RENDER_LAYER_UI 0x8000u
#define P3_RENDER_LAYER_BACKDROP 0x4000u

/* SPRITE flag layout: low bits select fidelity; the outline bit applies only
 * to Munchii and is ignored by other sprite ids. */
#define P3_RENDER_SPRITE_FIDELITY_MASK 0x0003u
#define P3_RENDER_SPRITE_MUNCHII_OUTLINE 0x0100u

void p3_render_list_init(P3RenderList *list);
int p3_render_push_clear(P3RenderList *list, uint16_t color);
int p3_render_push_rect(P3RenderList *list, int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color);
/* Rect on the front UI layer (menus, HUD) — drawn over the world. */
int p3_render_push_rect_ui(P3RenderList *list, int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color);
/* Rect on the back parallax layer — drawn behind the world. */
int p3_render_push_rect_bg(P3RenderList *list, int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color);
int p3_render_push_text(P3RenderList *list, int16_t x, int16_t y, const char *text, uint16_t color);
int p3_render_push_sprite(P3RenderList *list, int16_t x, int16_t y, const char *sprite_id, uint16_t flags);
int p3_render_push_tile(P3RenderList *list, int16_t x, int16_t y, const char *tile_id, uint16_t flags);
/* Period TV bezel overlay; `tier` selects the cabinet (0=1950s,1=90s,2=LCD).
 * Expanded to its many run-length rects by the PS1 renderer (not the list). */
int p3_render_push_bezel(P3RenderList *list, uint16_t tier);
uint32_t p3_render_list_hash(const P3RenderList *list);

#endif
