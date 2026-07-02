#ifndef P3_PS1_SPRITE_ASSETS_H
#define P3_PS1_SPRITE_ASSETS_H

#include <stdint.h>

#define P3_PS1_SPRITE_TEXTURE_X 640
#define P3_PS1_SPRITE_TEXTURE_Y 0
#define P3_PS1_SPRITE_ATLAS_W_PIXELS 256
#define P3_PS1_SPRITE_ATLAS_W_WORDS 64
#define P3_PS1_SPRITE_ATLAS_H 204
#define P3_PS1_SPRITE_CLUT_X 640
#define P3_PS1_SPRITE_CLUT_Y 240
#define P3_PS1_SPRITE_COUNT 15
#define P3_PS1_SPRITE_FRAME_COUNT 74
#define P3_PS1_SPRITE_ATLAS_U32_COUNT 6528
#define P3_PS1_SPRITE_CLUT_U32_COUNT 120

typedef struct P3Ps1SpriteFrame {
    uint8_t u;
    uint8_t v;
    uint8_t w;
    uint8_t h;
} P3Ps1SpriteFrame;

typedef struct P3Ps1SpriteAsset {
    const char *id;
    uint16_t clut_x;
    uint16_t clut_y;
    uint16_t frame_start;
    uint16_t frame_count;
} P3Ps1SpriteAsset;

extern const uint32_t p3_ps1_sprite_atlas_words[P3_PS1_SPRITE_ATLAS_U32_COUNT];
extern const uint32_t p3_ps1_sprite_clut_words[P3_PS1_SPRITE_CLUT_U32_COUNT];
extern const P3Ps1SpriteFrame p3_ps1_sprite_frames[P3_PS1_SPRITE_FRAME_COUNT];
extern const P3Ps1SpriteAsset p3_ps1_sprite_assets[P3_PS1_SPRITE_COUNT];

const P3Ps1SpriteAsset *p3_ps1_sprite_asset_find(const char *id);

#endif
