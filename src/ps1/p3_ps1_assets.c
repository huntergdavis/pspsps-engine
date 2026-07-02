#include "p3_ps1_assets.h"

#include <string.h>
#include <psxgpu.h>

void p3_ps1_assets_init(P3Ps1Assets *assets)
{
    memset(assets, 0, sizeof(*assets));
    assets->sprite_atlas_bytes = P3_PS1_SPRITE_ATLAS_W_WORDS * P3_PS1_SPRITE_ATLAS_H * 2u;
    assets->sprite_clut_bytes = P3_PS1_SPRITE_COUNT * 16u * 2u;
}

void p3_ps1_assets_upload(P3Ps1Assets *assets)
{
    RECT atlas_rect;
    RECT clut_rect;

    setRECT(
        &atlas_rect,
        P3_PS1_SPRITE_TEXTURE_X,
        P3_PS1_SPRITE_TEXTURE_Y,
        P3_PS1_SPRITE_ATLAS_W_WORDS,
        P3_PS1_SPRITE_ATLAS_H
    );
    setRECT(
        &clut_rect,
        P3_PS1_SPRITE_CLUT_X,
        P3_PS1_SPRITE_CLUT_Y,
        16,
        P3_PS1_SPRITE_COUNT
    );

    LoadImage(&atlas_rect, p3_ps1_sprite_atlas_words);
    LoadImage(&clut_rect, p3_ps1_sprite_clut_words);
    DrawSync(0);
    assets->sprites_uploaded = 1u;
}

const P3Ps1SpriteAsset *p3_ps1_assets_find_sprite(const P3Ps1Assets *assets, const char *id)
{
    if (assets == 0 || assets->sprites_uploaded == 0u) {
        return 0;
    }
    return p3_ps1_sprite_asset_find(id);
}

const P3Ps1SpriteFrame *p3_ps1_assets_sprite_frame(const P3Ps1SpriteAsset *sprite, uint16_t frame_index)
{
    if (sprite == 0 || sprite->frame_count == 0u) {
        return 0;
    }
    frame_index = (uint16_t)(frame_index % sprite->frame_count);
    return &p3_ps1_sprite_frames[sprite->frame_start + frame_index];
}
