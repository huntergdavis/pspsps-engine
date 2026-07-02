#ifndef P3_P2D_H
#define P3_P2D_H

#include <stdint.h>
#include <stddef.h>

#define P3_P2D_VERSION 1u
#define P3_P2D_ALIGNMENT 2048u
#define P3_P2D_HEADER_SIZE 32u
#define P3_P2D_CHUNK_RECORD_SIZE 32u
#define P3_P2D_MAX_CHUNKS 16u
#define P3_P2D_KIND_COMMON 1u
#define P3_P2D_KIND_LEVEL 2u

typedef enum P3P2DStatus {
    P3_P2D_OK = 0,
    P3_P2D_TOO_SMALL,
    P3_P2D_BAD_MAGIC,
    P3_P2D_UNSUPPORTED,
    P3_P2D_BAD_KIND,
    P3_P2D_BAD_LAYOUT
} P3P2DStatus;

typedef struct P3P2DChunkInfo {
    char type[5];
    char memory[5];
    uint32_t offset;
    uint32_t compressed_size;
    uint32_t uncompressed_size;
    uint32_t crc32;
    uint16_t flags;
    uint16_t alignment;
} P3P2DChunkInfo;

typedef struct P3P2DBundleInfo {
    uint16_t kind;
    uint32_t chunk_count;
    uint32_t file_size;
    uint32_t alignment;
    P3P2DChunkInfo chunks[P3_P2D_MAX_CHUNKS];
} P3P2DBundleInfo;

P3P2DStatus p3_p2d_parse_header(const uint8_t *data, size_t size, uint16_t expected_kind, P3P2DBundleInfo *out);
const char *p3_p2d_status_name(P3P2DStatus status);

#endif
