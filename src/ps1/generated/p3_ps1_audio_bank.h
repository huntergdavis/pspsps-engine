#ifndef P3_PS1_AUDIO_BANK_H
#define P3_PS1_AUDIO_BANK_H

#include "p3_audio.h"

#include <stdint.h>

#define P3_PS1_AUDIO_BANK_FORMAT "pspsps-ps1-resident-sfx-v1"
#define P3_PS1_AUDIO_BANK_SLOT_COUNT 8u
#define P3_PS1_AUDIO_BANK_SAMPLE_BYTES 64u
#define P3_PS1_AUDIO_BANK_BYTES 512u

typedef struct P3Ps1AudioResidentSample {
    const uint32_t *words;
    const char *id;
    uint16_t byte_count;
    uint16_t sample_rate;
} P3Ps1AudioResidentSample;

extern const P3Ps1AudioResidentSample p3_ps1_audio_resident_bank[P3_AUDIO_SFX_SLOT_COUNT];

#endif
