#ifndef P3_PS1_ASSETS_H
#define P3_PS1_ASSETS_H

#include "generated/p3_ps1_sprite_assets.h"

#include <stdint.h>

typedef struct P3Ps1Assets {
    uint8_t sprites_uploaded;
    uint32_t sprite_atlas_bytes;
    uint32_t sprite_clut_bytes;
} P3Ps1Assets;

void p3_ps1_assets_init(P3Ps1Assets *assets);
void p3_ps1_assets_upload(P3Ps1Assets *assets);
const P3Ps1SpriteAsset *p3_ps1_assets_find_sprite(const P3Ps1Assets *assets, const char *id);
const P3Ps1SpriteFrame *p3_ps1_assets_sprite_frame(const P3Ps1SpriteAsset *sprite, uint16_t frame_index);

#endif
