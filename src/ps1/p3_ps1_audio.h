#ifndef P3_PS1_AUDIO_H
#define P3_PS1_AUDIO_H

#include "p3_audio.h"
#include "generated/p3_ps1_audio_bank.h"

#include <stdint.h>

#define P3_PS1_AUDIO_SPU_DATA_START 0x1010u
#define P3_PS1_AUDIO_SPU_RAM_BYTES (512u * 1024u)
#define P3_PS1_AUDIO_VOICE_COUNT 8u
#define P3_PS1_AUDIO_SAMPLE_BYTES P3_PS1_AUDIO_BANK_SAMPLE_BYTES
#define P3_PS1_AUDIO_RESIDENT_BANK_BYTES P3_PS1_AUDIO_BANK_BYTES
#define P3_PS1_AUDIO_MAX_VOLUME 0x3000u

typedef struct P3Ps1Audio {
    uint8_t initialized;
    uint8_t uploaded;
    uint8_t next_voice;
    uint8_t reserved;
    uint32_t bank_bytes;
    uint32_t spu_start;
    uint32_t spu_end;
    uint32_t played_events;
    uint32_t dropped_events;
    uint32_t sample_spu_addr[P3_AUDIO_SFX_SLOT_COUNT];
    uint16_t sample_pitch[P3_AUDIO_SFX_SLOT_COUNT];
    uint8_t sample_loaded[P3_AUDIO_SFX_SLOT_COUNT];
} P3Ps1Audio;

void p3_ps1_audio_init(P3Ps1Audio *audio);
void p3_ps1_audio_upload(P3Ps1Audio *audio);
void p3_ps1_audio_play_list(P3Ps1Audio *audio, const P3AudioList *list);
void p3_ps1_audio_play_slot(P3Ps1Audio *audio, uint8_t slot, uint8_t volume, int8_t pan);
uint32_t p3_ps1_audio_resident_bank_bytes(void);

#endif
