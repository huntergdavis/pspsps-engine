#include "p3_ps1_cd.h"

#include <stdio.h>
#include <string.h>
#include <psxcd.h>

static uint32_t p2d_sector_buffer[P3_P2D_ALIGNMENT / sizeof(uint32_t)];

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

static int read_first_sector(const char *path, uint16_t expected_kind, P3Ps1CdBundleProbe *out)
{
    CdlFILE file;
    P3P2DBundleInfo info;

    clear_bundle(out);
    if (CdSearchFile(&file, path) == 0) {
        out->status = P3_P2D_BAD_MAGIC;
        return 0;
    }

    CdControl(CdlSetloc, (uint8_t *)&file.pos, 0);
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

    CdInit();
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
