#ifndef P3_PS1_AUDIO_BANK_H
#define P3_PS1_AUDIO_BANK_H

#include "p3_audio.h"

#include <stdint.h>

#define P3_PS1_AUDIO_BANK_FORMAT "zoomies-ps1-resident-sfx-v2"
#define P3_PS1_AUDIO_BANK_SLOT_COUNT 16u
#define P3_PS1_AUDIO_BANK_BYTES 60288u
#define P3_PS1_AUDIO_BANK_MAX_BYTES 65536u

typedef struct P3Ps1AudioResidentSample {
    const uint32_t *words;
    const char *id;
    uint32_t byte_count;
    uint32_t sample_rate;
} P3Ps1AudioResidentSample;

extern const P3Ps1AudioResidentSample p3_ps1_audio_resident_bank[P3_AUDIO_SFX_SLOT_COUNT];

#endif
