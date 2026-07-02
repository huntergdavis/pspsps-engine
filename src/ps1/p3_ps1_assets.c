#include "p3_ps1_assets.h"

#include <string.h>
#include <psxgpu.h>

#include "p3_ps1_cd.h"

#define P3_PS1_ALIGN_SECTOR(value) (((value) + P3_P2D_ALIGNMENT - 1u) & ~(P3_P2D_ALIGNMENT - 1u))
#define P3_PS1_SPRITE_ATLAS_BYTES (P3_PS1_SPRITE_ATLAS_W_WORDS * P3_PS1_SPRITE_ATLAS_H * 2u)
#define P3_PS1_SPRITE_CLUT_BYTES (P3_PS1_SPRITE_COUNT * 16u * 2u)
#define P3_PS1_SPRITE_FRAME_RECORD_BYTES 8u
#define P3_PS1_SPRITE_ASSET_RECORD_BYTES 32u
#define P3_PS1_SPRITE_FRAME_CHUNK_BYTES (4u + P3_PS1_SPRITE_FRAME_COUNT * P3_PS1_SPRITE_FRAME_RECORD_BYTES)
#define P3_PS1_SPRITE_ASSET_CHUNK_BYTES (4u + P3_PS1_SPRITE_COUNT * P3_PS1_SPRITE_ASSET_RECORD_BYTES)
#define P3_PS1_SPRITE_ATLAS_READ_BYTES P3_PS1_ALIGN_SECTOR(P3_PS1_SPRITE_ATLAS_BYTES)
#define P3_PS1_SPRITE_CLUT_READ_BYTES P3_PS1_ALIGN_SECTOR(P3_PS1_SPRITE_CLUT_BYTES)
#define P3_PS1_SPRITE_FRAME_READ_BYTES P3_PS1_ALIGN_SECTOR(P3_PS1_SPRITE_FRAME_CHUNK_BYTES)
#define P3_PS1_SPRITE_ASSET_READ_BYTES P3_PS1_ALIGN_SECTOR(P3_PS1_SPRITE_ASSET_CHUNK_BYTES)

static uint32_t sprite_atlas_buffer[P3_PS1_SPRITE_ATLAS_READ_BYTES / sizeof(uint32_t)];
static uint32_t sprite_clut_buffer[P3_PS1_SPRITE_CLUT_READ_BYTES / sizeof(uint32_t)];
static uint32_t sprite_frame_chunk_buffer[P3_PS1_SPRITE_FRAME_READ_BYTES / sizeof(uint32_t)];
static uint32_t sprite_asset_chunk_buffer[P3_PS1_SPRITE_ASSET_READ_BYTES / sizeof(uint32_t)];

static uint16_t read_u16(const uint8_t *data)
{
    return (uint16_t)data[0] | (uint16_t)((uint16_t)data[1] << 8u);
}

static int parse_sprite_frames(P3Ps1Assets *assets, const uint8_t *data, uint32_t size)
{
    uint16_t count;
    uint16_t stride;

    if (size != P3_PS1_SPRITE_FRAME_CHUNK_BYTES) {
        return 0;
    }

    count = read_u16(&data[0]);
    stride = read_u16(&data[2]);
    if (count != P3_PS1_SPRITE_FRAME_COUNT || stride != P3_PS1_SPRITE_FRAME_RECORD_BYTES) {
        return 0;
    }

    for (uint16_t i = 0u; i < count; i++) {
        const uint8_t *record = &data[4u + (uint32_t)i * stride];
        uint16_t u = read_u16(&record[0]);
        uint16_t v = read_u16(&record[2]);
        uint16_t w = read_u16(&record[4]);
        uint16_t h = read_u16(&record[6]);
        if (u > 255u || v > 255u || w > 255u || h > 255u) {
            return 0;
        }
        assets->frames[i].u = (uint8_t)u;
        assets->frames[i].v = (uint8_t)v;
        assets->frames[i].w = (uint8_t)w;
        assets->frames[i].h = (uint8_t)h;
    }

    assets->frame_count = count;
    return 1;
}

static int parse_sprite_assets(P3Ps1Assets *assets, const uint8_t *data, uint32_t size)
{
    uint16_t count;
    uint16_t stride;

    if (size != P3_PS1_SPRITE_ASSET_CHUNK_BYTES) {
        return 0;
    }

    count = read_u16(&data[0]);
    stride = read_u16(&data[2]);
    if (count != P3_PS1_SPRITE_COUNT || stride != P3_PS1_SPRITE_ASSET_RECORD_BYTES || assets->frame_count == 0u) {
        return 0;
    }

    for (uint16_t i = 0u; i < count; i++) {
        const uint8_t *record = &data[4u + (uint32_t)i * stride];
        uint16_t clut_x = read_u16(&record[24]);
        uint16_t clut_y = read_u16(&record[26]);
        uint16_t frame_start = read_u16(&record[28]);
        uint16_t frame_count = read_u16(&record[30]);

        memcpy(assets->sprite_ids[i], record, P3_PS1_SPRITE_ID_CAPACITY - 1u);
        assets->sprite_ids[i][P3_PS1_SPRITE_ID_CAPACITY - 1u] = '\0';
        if (assets->sprite_ids[i][0] == '\0' || frame_count == 0u ||
            (uint32_t)frame_start + frame_count > assets->frame_count) {
            return 0;
        }

        assets->sprites[i].id = assets->sprite_ids[i];
        assets->sprites[i].clut_x = clut_x;
        assets->sprites[i].clut_y = clut_y;
        assets->sprites[i].frame_start = frame_start;
        assets->sprites[i].frame_count = frame_count;
    }

    assets->sprite_count = count;
    return 1;
}

void p3_ps1_assets_init(P3Ps1Assets *assets)
{
    if (assets == 0) {
        return;
    }
    memset(assets, 0, sizeof(*assets));
    assets->sprite_atlas_bytes = P3_PS1_SPRITE_ATLAS_BYTES;
    assets->sprite_clut_bytes = P3_PS1_SPRITE_CLUT_BYTES;
}

int p3_ps1_assets_load_from_cd(P3Ps1Assets *assets)
{
    uint32_t atlas_size;
    uint32_t clut_size;
    uint32_t frame_size;
    uint32_t asset_size;

    if (assets == 0) {
        return 0;
    }

    assets->sprites_uploaded = 0u;
    assets->sprite_bundle_loaded = 0u;
    assets->sprite_count = 0u;
    assets->frame_count = 0u;

    if (!p3_ps1_cd_read_common_chunk("SPAT", sprite_atlas_buffer, P3_PS1_SPRITE_ATLAS_READ_BYTES, &atlas_size) ||
        atlas_size != P3_PS1_SPRITE_ATLAS_BYTES) {
        return 0;
    }
    if (!p3_ps1_cd_read_common_chunk("SPCL", sprite_clut_buffer, P3_PS1_SPRITE_CLUT_READ_BYTES, &clut_size) ||
        clut_size != P3_PS1_SPRITE_CLUT_BYTES) {
        return 0;
    }
    if (!p3_ps1_cd_read_common_chunk("SPFR", sprite_frame_chunk_buffer, P3_PS1_SPRITE_FRAME_READ_BYTES, &frame_size) ||
        !parse_sprite_frames(assets, (const uint8_t *)sprite_frame_chunk_buffer, frame_size)) {
        return 0;
    }
    if (!p3_ps1_cd_read_common_chunk("SPAS", sprite_asset_chunk_buffer, P3_PS1_SPRITE_ASSET_READ_BYTES, &asset_size) ||
        !parse_sprite_assets(assets, (const uint8_t *)sprite_asset_chunk_buffer, asset_size)) {
        assets->sprite_count = 0u;
        assets->frame_count = 0u;
        return 0;
    }

    assets->sprite_atlas_bytes = atlas_size;
    assets->sprite_clut_bytes = clut_size;
    assets->sprite_bundle_loaded = 1u;
    return 1;
}

void p3_ps1_assets_upload(P3Ps1Assets *assets)
{
    RECT atlas_rect;
    RECT clut_rect;

    if (assets == 0) {
        return;
    }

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

    if (assets->sprite_bundle_loaded == 0u) {
        assets->sprites_uploaded = 0u;
        return;
    }

    LoadImage(&atlas_rect, sprite_atlas_buffer);
    LoadImage(&clut_rect, sprite_clut_buffer);
    DrawSync(0);
    assets->sprites_uploaded = 1u;
}

const P3Ps1SpriteAsset *p3_ps1_assets_find_sprite(const P3Ps1Assets *assets, const char *id)
{
    if (assets == 0 || assets->sprites_uploaded == 0u) {
        return 0;
    }
    if (id == 0) {
        return 0;
    }

    for (uint16_t i = 0u; i < assets->sprite_count; i++) {
        if (strcmp(assets->sprites[i].id, id) == 0) {
            return &assets->sprites[i];
        }
    }
    return 0;
}

const P3Ps1SpriteFrame *p3_ps1_assets_sprite_frame(
    const P3Ps1Assets *assets,
    const P3Ps1SpriteAsset *sprite,
    uint16_t frame_index
)
{
    if (assets == 0 || assets->sprites_uploaded == 0u || sprite == 0 || sprite->frame_count == 0u) {
        return 0;
    }
    frame_index = (uint16_t)(frame_index % sprite->frame_count);
    if ((uint32_t)sprite->frame_start + frame_index >= assets->frame_count) {
        return 0;
    }
    return &assets->frames[sprite->frame_start + frame_index];
}
