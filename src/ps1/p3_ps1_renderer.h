#ifndef P3_PS1_RENDERER_H
#define P3_PS1_RENDERER_H

#include "p3_ps1_assets.h"
#include "p3_render.h"

#include <stdint.h>
#include <psxgpu.h>

#define P3_PS1_SCREEN_W 320
#define P3_PS1_SCREEN_H 240
#define P3_PS1_OT_LENGTH 16
#define P3_PS1_PRIM_BYTES 65536

typedef struct P3Ps1DrawBuffer {
    DISPENV disp;
    DRAWENV draw;
    uint32_t ot[P3_PS1_OT_LENGTH];
    uint32_t prim_words[P3_PS1_PRIM_BYTES / 4u];
} P3Ps1DrawBuffer;

typedef struct P3Ps1Renderer {
    P3Ps1DrawBuffer buffers[2];
    uint8_t *next_prim;
    uint8_t *prim_limit;
    int active_buffer;
    uint32_t overflowed;       /* prim buffer exhausted this frame */
    uint32_t last_overflowed;  /* ...on the previous frame (surfaced on screen) */
    uint32_t frame_counter;
    uint8_t bezel_tier;        /* period-TV bezel currently uploaded to VRAM, or 0xFF */
    const P3Ps1Assets *assets;
} P3Ps1Renderer;

void p3_ps1_renderer_init(P3Ps1Renderer *renderer, const P3Ps1Assets *assets);
void p3_ps1_renderer_render(P3Ps1Renderer *renderer, const P3RenderList *list);

#endif
