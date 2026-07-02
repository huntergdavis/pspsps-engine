#include "p3_level.h"

#include <string.h>

#define P3_LEVEL_HEADER_BYTES 72u
#define P3_LEVEL_TILE_RECORD_BYTES 8u
#define P3_LEVEL_ENTITY_RECORD_BYTES 8u
#define P3_LEVEL_CHECKPOINT_RECORD_BYTES 4u
#define P3_LEVEL_PROP_RECORD_BYTES 8u

static uint16_t read_u16(const uint8_t *data)
{
    return (uint16_t)data[0] | (uint16_t)((uint16_t)data[1] << 8u);
}

static int checked_chunk(const P3LevelChunk *chunk)
{
    return chunk != 0 && chunk->data != 0;
}

static void copy_fixed_string(char *out, size_t capacity, const uint8_t *data, size_t width)
{
    size_t copy = width;

    if (copy >= capacity) {
        copy = capacity - 1u;
    }
    memcpy(out, data, copy);
    out[copy] = '\0';
}

static int fixed_string_is_valid(const uint8_t *data, size_t width)
{
    if (width == 0u) {
        return 0;
    }
    return data[width - 1u] == '\0';
}

static P3LevelStatus parse_header(P3Level *level, const P3LevelChunk *chunk)
{
    uint32_t tile_area;
    uint16_t tile_span_count;
    uint16_t entity_count;
    uint16_t checkpoint_count;

    if (!checked_chunk(chunk)) {
        return P3_LEVEL_BAD_ARGUMENT;
    }
    if (chunk->size != P3_LEVEL_HEADER_BYTES ||
        !fixed_string_is_valid(&chunk->data[0], P3_LEVEL_ID_CAPACITY) ||
        !fixed_string_is_valid(&chunk->data[32], P3_LEVEL_THEME_CAPACITY)) {
        return P3_LEVEL_BAD_SIZE;
    }

    copy_fixed_string(level->id, sizeof(level->id), &chunk->data[0], P3_LEVEL_ID_CAPACITY);
    copy_fixed_string(level->theme, sizeof(level->theme), &chunk->data[32], P3_LEVEL_THEME_CAPACITY);
    if (level->id[0] == '\0' || level->theme[0] == '\0') {
        return P3_LEVEL_BAD_COUNT;
    }

    level->width_tiles = read_u16(&chunk->data[48]);
    level->height_tiles = read_u16(&chunk->data[50]);
    level->spawn_x = read_u16(&chunk->data[52]);
    level->spawn_y = read_u16(&chunk->data[54]);
    level->goal_x = read_u16(&chunk->data[56]);
    level->goal_y = read_u16(&chunk->data[58]);
    level->gold_seconds = read_u16(&chunk->data[60]);
    level->silver_seconds = read_u16(&chunk->data[62]);
    tile_span_count = read_u16(&chunk->data[64]);
    level->tile_cell_count = read_u16(&chunk->data[66]);
    entity_count = read_u16(&chunk->data[68]);
    checkpoint_count = read_u16(&chunk->data[70]);

    if (level->width_tiles == 0u || level->width_tiles > P3_LEVEL_MAX_WIDTH_TILES ||
        level->height_tiles == 0u || level->height_tiles > P3_LEVEL_MAX_HEIGHT_TILES ||
        level->spawn_x >= level->width_tiles || level->spawn_y >= level->height_tiles ||
        level->goal_x >= level->width_tiles || level->goal_y >= level->height_tiles) {
        return P3_LEVEL_BAD_COUNT;
    }
    if (tile_span_count == 0u || tile_span_count > P3_LEVEL_MAX_TILE_SPANS ||
        entity_count > P3_LEVEL_MAX_ENTITIES ||
        checkpoint_count > P3_LEVEL_MAX_CHECKPOINTS) {
        return P3_LEVEL_BAD_COUNT;
    }

    tile_area = (uint32_t)level->width_tiles * level->height_tiles;
    if (level->tile_cell_count == 0u || level->tile_cell_count > tile_area) {
        return P3_LEVEL_BAD_COUNT;
    }

    level->tile_span_count = tile_span_count;
    level->entity_count = entity_count;
    level->checkpoint_count = checkpoint_count;
    return P3_LEVEL_OK;
}

static P3LevelStatus parse_string_table(
    const P3LevelChunk *chunk,
    char out[][P3_LEVEL_KIND_CAPACITY],
    uint16_t max_count,
    uint16_t *out_count
)
{
    uint16_t count;
    uint16_t width;
    size_t expected;

    if (!checked_chunk(chunk) || out == 0 || out_count == 0) {
        return P3_LEVEL_BAD_ARGUMENT;
    }
    if (chunk->size < 4u) {
        return P3_LEVEL_BAD_SIZE;
    }

    count = read_u16(&chunk->data[0]);
    width = read_u16(&chunk->data[2]);
    if (width != P3_LEVEL_KIND_CAPACITY || count > max_count) {
        return P3_LEVEL_UNSUPPORTED;
    }

    expected = 4u + (size_t)count * width;
    if (chunk->size != expected) {
        return P3_LEVEL_BAD_SIZE;
    }

    for (uint16_t i = 0u; i < count; i++) {
        const uint8_t *text = &chunk->data[4u + (size_t)i * width];
        if (!fixed_string_is_valid(text, width)) {
            return P3_LEVEL_BAD_SIZE;
        }
        copy_fixed_string(out[i], P3_LEVEL_KIND_CAPACITY, text, width);
        if (out[i][0] == '\0') {
            return P3_LEVEL_BAD_COUNT;
        }
    }

    *out_count = count;
    return P3_LEVEL_OK;
}

static P3LevelStatus parse_tile_spans(P3Level *level, const P3LevelChunk *chunk)
{
    uint16_t count;
    uint16_t stride;
    uint32_t summed_cells = 0u;

    if (!checked_chunk(chunk)) {
        return P3_LEVEL_BAD_ARGUMENT;
    }
    if (chunk->size < 4u) {
        return P3_LEVEL_BAD_SIZE;
    }

    count = read_u16(&chunk->data[0]);
    stride = read_u16(&chunk->data[2]);
    if (count != level->tile_span_count || stride != P3_LEVEL_TILE_RECORD_BYTES ||
        chunk->size != 4u + (size_t)count * stride) {
        return P3_LEVEL_BAD_SIZE;
    }

    for (uint16_t i = 0u; i < count; i++) {
        const uint8_t *record = &chunk->data[4u + (size_t)i * stride];
        P3LevelTileSpan *span = &level->tile_spans[i];

        span->x = read_u16(&record[0]);
        span->y = read_u16(&record[2]);
        span->len = read_u16(&record[4]);
        span->kind = read_u16(&record[6]);

        if (span->len == 0u || span->x >= level->width_tiles || span->y >= level->height_tiles ||
            span->len > level->width_tiles - span->x || span->kind >= level->tile_kind_count) {
            return P3_LEVEL_BAD_REFERENCE;
        }
        summed_cells += span->len;
    }

    if (summed_cells != level->tile_cell_count) {
        return P3_LEVEL_BAD_COUNT;
    }
    return P3_LEVEL_OK;
}

static P3LevelStatus parse_entities(P3Level *level, const P3LevelChunk *chunk)
{
    uint16_t count;
    uint16_t stride;

    if (!checked_chunk(chunk)) {
        return P3_LEVEL_BAD_ARGUMENT;
    }
    if (chunk->size < 4u) {
        return P3_LEVEL_BAD_SIZE;
    }

    count = read_u16(&chunk->data[0]);
    stride = read_u16(&chunk->data[2]);
    if (count != level->entity_count || stride != P3_LEVEL_ENTITY_RECORD_BYTES ||
        chunk->size != 4u + (size_t)count * stride) {
        return P3_LEVEL_BAD_SIZE;
    }

    for (uint16_t i = 0u; i < count; i++) {
        const uint8_t *record = &chunk->data[4u + (size_t)i * stride];
        P3LevelEntity *entity = &level->entities[i];

        entity->x = read_u16(&record[0]);
        entity->y = read_u16(&record[2]);
        entity->kind = read_u16(&record[4]);
        entity->prop_count = read_u16(&record[6]);

        if (entity->x >= level->width_tiles || entity->y >= level->height_tiles ||
            entity->kind >= level->entity_kind_count || entity->prop_count > P3_LEVEL_MAX_PROPS) {
            return P3_LEVEL_BAD_REFERENCE;
        }
    }

    return P3_LEVEL_OK;
}

static P3LevelStatus parse_checkpoints(P3Level *level, const P3LevelChunk *chunk)
{
    uint16_t count;
    uint16_t stride;

    if (!checked_chunk(chunk)) {
        return P3_LEVEL_BAD_ARGUMENT;
    }
    if (chunk->size < 4u) {
        return P3_LEVEL_BAD_SIZE;
    }

    count = read_u16(&chunk->data[0]);
    stride = read_u16(&chunk->data[2]);
    if (count != level->checkpoint_count || stride != P3_LEVEL_CHECKPOINT_RECORD_BYTES ||
        chunk->size != 4u + (size_t)count * stride) {
        return P3_LEVEL_BAD_SIZE;
    }

    for (uint16_t i = 0u; i < count; i++) {
        const uint8_t *record = &chunk->data[4u + (size_t)i * stride];
        P3LevelCheckpoint *checkpoint = &level->checkpoints[i];

        checkpoint->x = read_u16(&record[0]);
        checkpoint->y = read_u16(&record[2]);
        if (checkpoint->x >= level->width_tiles || checkpoint->y >= level->height_tiles) {
            return P3_LEVEL_BAD_REFERENCE;
        }
    }

    return P3_LEVEL_OK;
}

static P3LevelStatus parse_props(P3Level *level, const P3LevelChunk *chunk)
{
    uint16_t count;
    uint16_t stride;
    uint16_t per_entity[P3_LEVEL_MAX_ENTITIES];

    if (!checked_chunk(chunk)) {
        return P3_LEVEL_BAD_ARGUMENT;
    }
    if (chunk->size < 4u) {
        return P3_LEVEL_BAD_SIZE;
    }

    count = read_u16(&chunk->data[0]);
    stride = read_u16(&chunk->data[2]);
    if (count > P3_LEVEL_MAX_PROPS || stride != P3_LEVEL_PROP_RECORD_BYTES ||
        chunk->size != 4u + (size_t)count * stride) {
        return P3_LEVEL_BAD_SIZE;
    }

    memset(per_entity, 0, sizeof(per_entity));
    for (uint16_t i = 0u; i < count; i++) {
        const uint8_t *record = &chunk->data[4u + (size_t)i * stride];
        P3LevelProp *prop = &level->props[i];
        uint16_t reserved = read_u16(&record[6]);

        prop->entity = read_u16(&record[0]);
        prop->key = read_u16(&record[2]);
        prop->value = read_u16(&record[4]);
        if (reserved != 0u || prop->entity >= level->entity_count ||
            prop->key >= level->prop_key_count || prop->value >= level->prop_value_count) {
            return P3_LEVEL_BAD_REFERENCE;
        }
        per_entity[prop->entity]++;
    }

    for (uint16_t i = 0u; i < level->entity_count; i++) {
        if (per_entity[i] != level->entities[i].prop_count) {
            return P3_LEVEL_BAD_COUNT;
        }
    }

    level->prop_count = count;
    return P3_LEVEL_OK;
}

void p3_level_init(P3Level *level)
{
    if (level == 0) {
        return;
    }
    memset(level, 0, sizeof(*level));
}

P3LevelStatus p3_level_parse_chunks(P3Level *level, const P3LevelChunks *chunks)
{
    P3Level parsed;
    P3LevelStatus status;

    if (level == 0 || chunks == 0) {
        return P3_LEVEL_BAD_ARGUMENT;
    }

    p3_level_init(&parsed);

    status = parse_header(&parsed, &chunks->header);
    if (status != P3_LEVEL_OK) {
        return status;
    }
    status = parse_string_table(&chunks->tile_kinds, parsed.tile_kinds, P3_LEVEL_MAX_TILE_KINDS, &parsed.tile_kind_count);
    if (status != P3_LEVEL_OK) {
        return status;
    }
    status = parse_string_table(&chunks->entity_kinds, parsed.entity_kinds, P3_LEVEL_MAX_ENTITY_KINDS, &parsed.entity_kind_count);
    if (status != P3_LEVEL_OK) {
        return status;
    }
    status = parse_string_table(&chunks->prop_keys, parsed.prop_keys, P3_LEVEL_MAX_PROPS, &parsed.prop_key_count);
    if (status != P3_LEVEL_OK) {
        return status;
    }
    status = parse_string_table(&chunks->prop_values, parsed.prop_values, P3_LEVEL_MAX_PROPS, &parsed.prop_value_count);
    if (status != P3_LEVEL_OK) {
        return status;
    }
    if (parsed.tile_kind_count == 0u || parsed.entity_kind_count == 0u) {
        return P3_LEVEL_BAD_COUNT;
    }

    status = parse_tile_spans(&parsed, &chunks->tile_spans);
    if (status != P3_LEVEL_OK) {
        return status;
    }
    status = parse_entities(&parsed, &chunks->entities);
    if (status != P3_LEVEL_OK) {
        return status;
    }
    status = parse_checkpoints(&parsed, &chunks->checkpoints);
    if (status != P3_LEVEL_OK) {
        return status;
    }
    status = parse_props(&parsed, &chunks->props);
    if (status != P3_LEVEL_OK) {
        return status;
    }

    parsed.loaded = 1u;
    *level = parsed;
    return P3_LEVEL_OK;
}

const char *p3_level_status_name(P3LevelStatus status)
{
    switch (status) {
    case P3_LEVEL_OK: return "ok";
    case P3_LEVEL_BAD_ARGUMENT: return "bad_argument";
    case P3_LEVEL_BAD_SIZE: return "bad_size";
    case P3_LEVEL_BAD_COUNT: return "bad_count";
    case P3_LEVEL_BAD_REFERENCE: return "bad_reference";
    case P3_LEVEL_UNSUPPORTED: return "unsupported";
    default: return "unknown";
    }
}

const char *p3_level_tile_kind(const P3Level *level, uint16_t index)
{
    if (level == 0 || index >= level->tile_kind_count) {
        return "";
    }
    return level->tile_kinds[index];
}

const char *p3_level_entity_kind(const P3Level *level, uint16_t index)
{
    if (level == 0 || index >= level->entity_kind_count) {
        return "";
    }
    return level->entity_kinds[index];
}

int p3_level_tile_kind_is_solid(const char *kind)
{
    if (kind == 0) {
        return 0;
    }
    return strcmp(kind, "ground") == 0 ||
           strcmp(kind, "brick") == 0 ||
           strcmp(kind, "pipe") == 0 ||
           strcmp(kind, "crumble") == 0;
}

int p3_level_tile_is_solid(const P3Level *level, uint16_t index)
{
    return p3_level_tile_kind_is_solid(p3_level_tile_kind(level, index));
}
