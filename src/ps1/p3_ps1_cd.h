#ifndef P3_PS1_CD_H
#define P3_PS1_CD_H

#include "p3_p2d.h"

#include <stdint.h>

typedef struct P3Ps1CdBundleProbe {
    P3P2DStatus status;
    uint32_t file_size;
    uint32_t chunk_count;
} P3Ps1CdBundleProbe;

typedef struct P3Ps1CdProbe {
    uint8_t cd_initialized;
    P3Ps1CdBundleProbe common;
    P3Ps1CdBundleProbe level001;
} P3Ps1CdProbe;

int p3_ps1_cd_init(void);
int p3_ps1_cd_wait_idle(uint32_t max_polls);
void p3_ps1_cd_probe_init(P3Ps1CdProbe *probe);
int p3_ps1_cd_probe_bundles(P3Ps1CdProbe *probe);
int p3_ps1_cd_read_common_chunk(const char *chunk_type, void *dst, uint32_t dst_capacity, uint32_t *out_size);
int p3_ps1_cd_read_level001_chunk(const char *chunk_type, void *dst, uint32_t dst_capacity, uint32_t *out_size);

#endif
