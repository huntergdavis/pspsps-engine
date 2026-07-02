#include "p3_p2d.h"

#include <string.h>

static uint16_t read_u16(const uint8_t *data)
{
    return (uint16_t)data[0] | (uint16_t)((uint16_t)data[1] << 8u);
}

static uint32_t read_u32(const uint8_t *data)
{
    return (uint32_t)data[0] |
           ((uint32_t)data[1] << 8u) |
           ((uint32_t)data[2] << 16u) |
           ((uint32_t)data[3] << 24u);
}

static void copy_tag(char out[5], const uint8_t *data)
{
    memcpy(out, data, 4u);
    out[4] = '\0';
}

P3P2DStatus p3_p2d_parse_header(const uint8_t *data, size_t size, uint16_t expected_kind, P3P2DBundleInfo *out)
{
    uint16_t version;
    uint16_t kind;
    uint32_t chunk_count;
    uint32_t header_size;
    uint32_t toc_size;
    uint32_t file_size;
    uint32_t alignment;

    if (data == 0 || out == 0 || size < P3_P2D_HEADER_SIZE) {
        return P3_P2D_TOO_SMALL;
    }
    if (data[0] != 'P' || data[1] != '2' || data[2] != 'D' || data[3] != '\0') {
        return P3_P2D_BAD_MAGIC;
    }

    version = read_u16(&data[4]);
    kind = read_u16(&data[6]);
    chunk_count = read_u32(&data[8]);
    header_size = read_u32(&data[12]);
    toc_size = read_u32(&data[16]);
    file_size = read_u32(&data[20]);
    alignment = read_u32(&data[24]);

    if (version != P3_P2D_VERSION || header_size != P3_P2D_HEADER_SIZE || alignment != P3_P2D_ALIGNMENT) {
        return P3_P2D_UNSUPPORTED;
    }
    if (expected_kind != 0u && kind != expected_kind) {
        return P3_P2D_BAD_KIND;
    }
    if (chunk_count == 0u || chunk_count > P3_P2D_MAX_CHUNKS) {
        return P3_P2D_BAD_LAYOUT;
    }
    if (toc_size != P3_P2D_HEADER_SIZE + chunk_count * P3_P2D_CHUNK_RECORD_SIZE) {
        return P3_P2D_BAD_LAYOUT;
    }
    if (size < toc_size) {
        return P3_P2D_TOO_SMALL;
    }
    if (file_size == 0u || (file_size % P3_P2D_ALIGNMENT) != 0u) {
        return P3_P2D_BAD_LAYOUT;
    }

    memset(out, 0, sizeof(*out));
    out->kind = kind;
    out->chunk_count = chunk_count;
    out->file_size = file_size;
    out->alignment = alignment;

    for (uint32_t i = 0u; i < chunk_count; i++) {
        const uint8_t *record = &data[P3_P2D_HEADER_SIZE + i * P3_P2D_CHUNK_RECORD_SIZE];
        P3P2DChunkInfo *chunk = &out->chunks[i];
        uint32_t offset;
        uint32_t compressed_size;
        uint32_t uncompressed_size;
        uint16_t flags;
        uint16_t chunk_alignment;

        copy_tag(chunk->type, &record[0]);
        copy_tag(chunk->memory, &record[4]);
        offset = read_u32(&record[8]);
        compressed_size = read_u32(&record[12]);
        uncompressed_size = read_u32(&record[16]);
        flags = read_u16(&record[24]);
        chunk_alignment = read_u16(&record[26]);

        if (offset < P3_P2D_ALIGNMENT || (offset % P3_P2D_ALIGNMENT) != 0u) {
            return P3_P2D_BAD_LAYOUT;
        }
        if (compressed_size != uncompressed_size || flags != 0u || chunk_alignment != P3_P2D_ALIGNMENT) {
            return P3_P2D_UNSUPPORTED;
        }
        if (compressed_size == 0u || offset > file_size || compressed_size > file_size - offset) {
            return P3_P2D_BAD_LAYOUT;
        }

        chunk->offset = offset;
        chunk->compressed_size = compressed_size;
        chunk->uncompressed_size = uncompressed_size;
        chunk->crc32 = read_u32(&record[20]);
        chunk->flags = flags;
        chunk->alignment = chunk_alignment;
    }

    return P3_P2D_OK;
}

const char *p3_p2d_status_name(P3P2DStatus status)
{
    switch (status) {
    case P3_P2D_OK: return "ok";
    case P3_P2D_TOO_SMALL: return "too_small";
    case P3_P2D_BAD_MAGIC: return "bad_magic";
    case P3_P2D_UNSUPPORTED: return "unsupported";
    case P3_P2D_BAD_KIND: return "bad_kind";
    case P3_P2D_BAD_LAYOUT: return "bad_layout";
    default: return "unknown";
    }
}
