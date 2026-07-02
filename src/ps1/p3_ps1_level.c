#include "p3_ps1_level.h"

#include "p3_p2d.h"
#include "p3_ps1_cd.h"

#include <stdio.h>

#define P3_PS1_LEVEL_CHUNK_CAPACITY P3_P2D_ALIGNMENT
#define P3_PS1_LEVEL_CHUNK_WORDS (P3_PS1_LEVEL_CHUNK_CAPACITY / sizeof(uint32_t))

typedef struct P3Ps1LevelChunkBuffer {
    uint32_t words[P3_PS1_LEVEL_CHUNK_WORDS];
    uint32_t size;
} P3Ps1LevelChunkBuffer;

static P3Ps1LevelChunkBuffer level_header_buffer;
static P3Ps1LevelChunkBuffer level_tile_kinds_buffer;
static P3Ps1LevelChunkBuffer level_entity_kinds_buffer;
static P3Ps1LevelChunkBuffer level_tile_spans_buffer;
static P3Ps1LevelChunkBuffer level_entities_buffer;
static P3Ps1LevelChunkBuffer level_checkpoints_buffer;
static P3Ps1LevelChunkBuffer level_props_buffer;
static P3Ps1LevelChunkBuffer level_prop_keys_buffer;
static P3Ps1LevelChunkBuffer level_prop_values_buffer;

static int read_level_chunk(const char *type, P3Ps1LevelChunkBuffer *buffer)
{
    if (!p3_ps1_cd_read_level001_chunk(type, buffer->words, P3_PS1_LEVEL_CHUNK_CAPACITY, &buffer->size)) {
        printf("LEVEL001 missing %s\n", type);
        return 0;
    }
    return 1;
}

static P3LevelChunk as_chunk(const P3Ps1LevelChunkBuffer *buffer)
{
    P3LevelChunk chunk;
    chunk.data = (const uint8_t *)buffer->words;
    chunk.size = buffer->size;
    return chunk;
}

int p3_ps1_level_load_from_cd(P3Level *level)
{
    P3LevelChunks chunks;
    P3Level parsed;
    P3LevelStatus status;

    if (level == 0) {
        return 0;
    }

    if (!read_level_chunk("LVHD", &level_header_buffer) ||
        !read_level_chunk("LTYP", &level_tile_kinds_buffer) ||
        !read_level_chunk("ETYP", &level_entity_kinds_buffer) ||
        !read_level_chunk("LVTL", &level_tile_spans_buffer) ||
        !read_level_chunk("LENT", &level_entities_buffer) ||
        !read_level_chunk("LCHK", &level_checkpoints_buffer) ||
        !read_level_chunk("EPRP", &level_props_buffer) ||
        !read_level_chunk("PKEY", &level_prop_keys_buffer) ||
        !read_level_chunk("PVAL", &level_prop_values_buffer)) {
        return 0;
    }

    chunks.header = as_chunk(&level_header_buffer);
    chunks.tile_kinds = as_chunk(&level_tile_kinds_buffer);
    chunks.entity_kinds = as_chunk(&level_entity_kinds_buffer);
    chunks.tile_spans = as_chunk(&level_tile_spans_buffer);
    chunks.entities = as_chunk(&level_entities_buffer);
    chunks.checkpoints = as_chunk(&level_checkpoints_buffer);
    chunks.props = as_chunk(&level_props_buffer);
    chunks.prop_keys = as_chunk(&level_prop_keys_buffer);
    chunks.prop_values = as_chunk(&level_prop_values_buffer);

    status = p3_level_parse_chunks(&parsed, &chunks);
    if (status != P3_LEVEL_OK) {
        printf("LEVEL001 parse %s\n", p3_level_status_name(status));
        return 0;
    }

    *level = parsed;
    printf(
        "LEVEL001 loaded %s %ux%u tiles=%u entities=%u\n",
        level->id,
        (unsigned)level->width_tiles,
        (unsigned)level->height_tiles,
        (unsigned)level->tile_span_count,
        (unsigned)level->entity_count
    );
    return 1;
}
