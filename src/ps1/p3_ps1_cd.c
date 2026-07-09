#include "p3_ps1_cd.h"

#include <stdio.h>
#include <string.h>
#include <psxcd.h>

static uint32_t p2d_sector_buffer[P3_P2D_ALIGNMENT / sizeof(uint32_t)];
static uint8_t p3_ps1_cd_initialized;

int p3_ps1_cd_init(void)
{
    if (p3_ps1_cd_initialized == 0u) {
        if (CdInit() == 0) {
            return 0;
        }
        p3_ps1_cd_initialized = 1u;
    }
    return 1;
}

int p3_ps1_cd_wait_idle(uint32_t max_polls)
{
    uint32_t i;

    for (i = 0u; i < max_polls; i++) {
        CdlIntrResult status = CdSync(1, 0);
        if (status == CdlComplete) {
            return 1;
        }
        if (status == CdlDiskError) {
            return 0;
        }
        if (CdControl(CdlNop, 0, 0) > 0) {
            return 1;
        }
    }
    return 0;
}

static void clear_bundle(P3Ps1CdBundleProbe *bundle)
{
    bundle->status = P3_P2D_TOO_SMALL;
    bundle->file_size = 0u;
    bundle->chunk_count = 0u;
}

void p3_ps1_cd_probe_init(P3Ps1CdProbe *probe)
{
    if (probe == 0) {
        return;
    }
    memset(probe, 0, sizeof(*probe));
    clear_bundle(&probe->common);
    clear_bundle(&probe->level001);
}

static int read_bundle_header(const char *path, uint16_t expected_kind, CdlFILE *file, P3P2DBundleInfo *info)
{
    if (CdSearchFile(file, path) == 0) {
        return 0;
    }

    if (!p3_ps1_cd_wait_idle(4096u)) {
        return 0;
    }
    if (CdControl(CdlSetloc, (uint8_t *)&file->pos, 0) == 0) {
        return 0;
    }
    if (CdRead(1, p2d_sector_buffer, CdlModeSpeed) == 0) {
        return 0;
    }
    if (CdReadSync(0, 0) < 0) {
        return 0;
    }

    return p3_p2d_parse_header((const uint8_t *)p2d_sector_buffer, P3_P2D_ALIGNMENT, expected_kind, info) == P3_P2D_OK &&
           info->file_size == (uint32_t)file->size;
}

static int read_first_sector(const char *path, uint16_t expected_kind, P3Ps1CdBundleProbe *out)
{
    CdlFILE file;
    P3P2DBundleInfo info;

    clear_bundle(out);
    if (CdSearchFile(&file, path) == 0) {
        out->status = P3_P2D_BAD_MAGIC;
        return 0;
    }

    if (!p3_ps1_cd_wait_idle(4096u)) {
        out->status = P3_P2D_TOO_SMALL;
        return 0;
    }
    if (CdControl(CdlSetloc, (uint8_t *)&file.pos, 0) == 0) {
        out->status = P3_P2D_TOO_SMALL;
        return 0;
    }
    if (CdRead(1, p2d_sector_buffer, CdlModeSpeed) == 0) {
        out->status = P3_P2D_TOO_SMALL;
        return 0;
    }
    if (CdReadSync(0, 0) < 0) {
        out->status = P3_P2D_TOO_SMALL;
        return 0;
    }

    out->status = p3_p2d_parse_header((const uint8_t *)p2d_sector_buffer, P3_P2D_ALIGNMENT, expected_kind, &info);
    if (out->status != P3_P2D_OK) {
        return 0;
    }
    if (info.file_size != (uint32_t)file.size) {
        out->status = P3_P2D_BAD_LAYOUT;
        return 0;
    }

    out->file_size = info.file_size;
    out->chunk_count = info.chunk_count;
    return 1;
}

int p3_ps1_cd_probe_bundles(P3Ps1CdProbe *probe)
{
    int common_ok;
    int level_ok;

    if (probe == 0) {
        return 0;
    }

    if (!p3_ps1_cd_init()) {
        return 0;
    }
    probe->cd_initialized = 1u;

    common_ok = read_first_sector("\\COMMON.P2D;1", P3_P2D_KIND_COMMON, &probe->common);
    level_ok = read_first_sector("\\LEVEL001.P2D;1", P3_P2D_KIND_LEVEL, &probe->level001);

    printf(
        "P2D probe common=%s/%lu/%lu level=%s/%lu/%lu\n",
        p3_p2d_status_name(probe->common.status),
        (unsigned long)probe->common.file_size,
        (unsigned long)probe->common.chunk_count,
        p3_p2d_status_name(probe->level001.status),
        (unsigned long)probe->level001.file_size,
        (unsigned long)probe->level001.chunk_count
    );

    return common_ok && level_ok;
}

static int read_bundle_chunk(
    const char *path,
    uint16_t expected_kind,
    const char *chunk_type,
    void *dst,
    uint32_t dst_capacity,
    uint32_t *out_size
)
{
    CdlFILE file;
    P3P2DBundleInfo info;
    const P3P2DChunkInfo *chunk = 0;
    uint32_t read_bytes;
    uint32_t file_lba;
    uint32_t start_sector;
    uint32_t sectors;
    CdlLOC loc;

    if (out_size != 0) {
        *out_size = 0u;
    }
    if (chunk_type == 0 || dst == 0 || dst_capacity == 0u) {
        return 0;
    }

    if (!p3_ps1_cd_init()) {
        return 0;
    }
    if (!read_bundle_header(path, expected_kind, &file, &info)) {
        return 0;
    }

    for (uint32_t i = 0u; i < info.chunk_count; i++) {
        if (strcmp(info.chunks[i].type, chunk_type) == 0) {
            chunk = &info.chunks[i];
            break;
        }
    }
    if (chunk == 0 || (chunk->offset % P3_P2D_ALIGNMENT) != 0u) {
        return 0;
    }

    read_bytes = (chunk->compressed_size + P3_P2D_ALIGNMENT - 1u) & ~(P3_P2D_ALIGNMENT - 1u);
    if (read_bytes == 0u || dst_capacity < read_bytes) {
        return 0;
    }

    file_lba = (uint32_t)CdPosToInt((CdlLOC *)&file.pos);
    start_sector = chunk->offset / P3_P2D_ALIGNMENT;
    sectors = read_bytes / P3_P2D_ALIGNMENT;
    CdIntToPos((int)(file_lba + start_sector), &loc);

    if (!p3_ps1_cd_wait_idle(4096u)) {
        return 0;
    }
    if (CdControl(CdlSetloc, (uint8_t *)&loc, 0) == 0) {
        return 0;
    }
    if (CdRead((int)sectors, (uint32_t *)dst, CdlModeSpeed) == 0) {
        return 0;
    }
    if (CdReadSync(0, 0) < 0) {
        return 0;
    }

    if (out_size != 0) {
        *out_size = chunk->compressed_size;
    }
    return 1;
}

int p3_ps1_cd_read_common_chunk(const char *chunk_type, void *dst, uint32_t dst_capacity, uint32_t *out_size)
{
    return read_bundle_chunk("\\COMMON.P2D;1", P3_P2D_KIND_COMMON, chunk_type, dst, dst_capacity, out_size);
}

int p3_ps1_cd_read_level001_chunk(const char *chunk_type, void *dst, uint32_t dst_capacity, uint32_t *out_size)
{
    return read_bundle_chunk("\\LEVEL001.P2D;1", P3_P2D_KIND_LEVEL, chunk_type, dst, dst_capacity, out_size);
}
