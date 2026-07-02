#ifndef P3_LEVEL_H
#define P3_LEVEL_H

#include <stddef.h>
#include <stdint.h>

#define P3_LEVEL_ID_CAPACITY 32u
#define P3_LEVEL_THEME_CAPACITY 16u
#define P3_LEVEL_KIND_CAPACITY 16u
#define P3_LEVEL_MAX_WIDTH_TILES 128u
#define P3_LEVEL_MAX_HEIGHT_TILES 32u
#define P3_LEVEL_MAX_TILE_KINDS 64u
#define P3_LEVEL_MAX_ENTITY_KINDS 64u
#define P3_LEVEL_MAX_TILE_SPANS 128u
#define P3_LEVEL_MAX_ENTITIES 64u
#define P3_LEVEL_MAX_CHECKPOINTS 16u
#define P3_LEVEL_MAX_PROPS 64u

typedef enum P3LevelStatus {
    P3_LEVEL_OK = 0,
    P3_LEVEL_BAD_ARGUMENT,
    P3_LEVEL_BAD_SIZE,
    P3_LEVEL_BAD_COUNT,
    P3_LEVEL_BAD_REFERENCE,
    P3_LEVEL_UNSUPPORTED
} P3LevelStatus;

typedef struct P3LevelChunk {
    const uint8_t *data;
    size_t size;
} P3LevelChunk;

typedef struct P3LevelChunks {
    P3LevelChunk header;
    P3LevelChunk tile_kinds;
    P3LevelChunk entity_kinds;
    P3LevelChunk tile_spans;
    P3LevelChunk entities;
    P3LevelChunk checkpoints;
    P3LevelChunk props;
    P3LevelChunk prop_keys;
    P3LevelChunk prop_values;
} P3LevelChunks;

typedef struct P3LevelTileSpan {
    uint16_t x;
    uint16_t y;
    uint16_t len;
    uint16_t kind;
} P3LevelTileSpan;

typedef struct P3LevelEntity {
    uint16_t x;
    uint16_t y;
    uint16_t kind;
    uint16_t prop_count;
} P3LevelEntity;

typedef struct P3LevelCheckpoint {
    uint16_t x;
    uint16_t y;
} P3LevelCheckpoint;

typedef struct P3LevelProp {
    uint16_t entity;
    uint16_t key;
    uint16_t value;
} P3LevelProp;

typedef struct P3Level {
    uint8_t loaded;
    char id[P3_LEVEL_ID_CAPACITY];
    char theme[P3_LEVEL_THEME_CAPACITY];
    uint16_t width_tiles;
    uint16_t height_tiles;
    uint16_t spawn_x;
    uint16_t spawn_y;
    uint16_t goal_x;
    uint16_t goal_y;
    uint16_t gold_seconds;
    uint16_t silver_seconds;
    uint16_t tile_cell_count;
    uint16_t tile_kind_count;
    uint16_t entity_kind_count;
    uint16_t tile_span_count;
    uint16_t entity_count;
    uint16_t checkpoint_count;
    uint16_t prop_count;
    uint16_t prop_key_count;
    uint16_t prop_value_count;
    char tile_kinds[P3_LEVEL_MAX_TILE_KINDS][P3_LEVEL_KIND_CAPACITY];
    char entity_kinds[P3_LEVEL_MAX_ENTITY_KINDS][P3_LEVEL_KIND_CAPACITY];
    char prop_keys[P3_LEVEL_MAX_PROPS][P3_LEVEL_KIND_CAPACITY];
    char prop_values[P3_LEVEL_MAX_PROPS][P3_LEVEL_KIND_CAPACITY];
    P3LevelTileSpan tile_spans[P3_LEVEL_MAX_TILE_SPANS];
    P3LevelEntity entities[P3_LEVEL_MAX_ENTITIES];
    P3LevelCheckpoint checkpoints[P3_LEVEL_MAX_CHECKPOINTS];
    P3LevelProp props[P3_LEVEL_MAX_PROPS];
} P3Level;

void p3_level_init(P3Level *level);
P3LevelStatus p3_level_parse_chunks(P3Level *level, const P3LevelChunks *chunks);
const char *p3_level_status_name(P3LevelStatus status);
const char *p3_level_tile_kind(const P3Level *level, uint16_t index);
const char *p3_level_entity_kind(const P3Level *level, uint16_t index);
int p3_level_tile_kind_is_solid(const char *kind);
int p3_level_tile_is_solid(const P3Level *level, uint16_t index);

#endif
