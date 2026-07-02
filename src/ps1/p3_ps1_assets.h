#ifndef P3_PS1_ASSETS_H
#define P3_PS1_ASSETS_H

#include "generated/p3_ps1_sprite_assets.h"

#include <stdint.h>

#define P3_PS1_SPRITE_ID_CAPACITY 25

typedef struct P3Ps1Assets {
    uint8_t sprites_uploaded;
    uint8_t sprite_bundle_loaded;
    uint16_t sprite_count;
    uint16_t frame_count;
    uint32_t sprite_atlas_bytes;
    uint32_t sprite_clut_bytes;
    P3Ps1SpriteFrame frames[P3_PS1_SPRITE_FRAME_COUNT];
    P3Ps1SpriteAsset sprites[P3_PS1_SPRITE_COUNT];
    char sprite_ids[P3_PS1_SPRITE_COUNT][P3_PS1_SPRITE_ID_CAPACITY];
} P3Ps1Assets;

void p3_ps1_assets_init(P3Ps1Assets *assets);
int p3_ps1_assets_load_from_cd(P3Ps1Assets *assets);
void p3_ps1_assets_upload(P3Ps1Assets *assets);
const P3Ps1SpriteAsset *p3_ps1_assets_find_sprite(const P3Ps1Assets *assets, const char *id);
const P3Ps1SpriteFrame *p3_ps1_assets_sprite_frame(
    const P3Ps1Assets *assets,
    const P3Ps1SpriteAsset *sprite,
    uint16_t frame_index
);

#endif
