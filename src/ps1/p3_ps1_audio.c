#include "p3_ps1_audio.h"

#include <stddef.h>
#include <string.h>
#include <psxspu.h>

typedef char P3Ps1AudioBankSizeCheck[
    (P3_PS1_AUDIO_BANK_SLOT_COUNT == P3_AUDIO_SFX_SLOT_COUNT &&
     P3_PS1_AUDIO_RESIDENT_BANK_BYTES == P3_PS1_AUDIO_BANK_BYTES &&
     P3_PS1_AUDIO_RESIDENT_BANK_BYTES > 0u &&
     P3_PS1_AUDIO_RESIDENT_BANK_BYTES <= P3_PS1_AUDIO_RESIDENT_BANK_MAX_BYTES &&
     (P3_PS1_AUDIO_RESIDENT_BANK_BYTES % 64u) == 0u) ? 1 : -1
];

#define P3_PS1_AUDIO_DMA4_CHANNEL 4u
#define P3_PS1_AUDIO_DMA_BUSY (1u << 24u)
#define P3_PS1_AUDIO_DMA_POLL_LIMIT 400000u
#define P3_PS1_AUDIO_DMA_ABORT 0x00000201u

static int wait_for_spu_dma(void)
{
    for (uint32_t poll = 0u; poll < P3_PS1_AUDIO_DMA_POLL_LIMIT; poll++) {
        if ((DMA_CHCR(P3_PS1_AUDIO_DMA4_CHANNEL) & P3_PS1_AUDIO_DMA_BUSY) == 0u) {
            return 1;
        }
    }

    DMA_CHCR(P3_PS1_AUDIO_DMA4_CHANNEL) = P3_PS1_AUDIO_DMA_ABORT;
    return 0;
}

static void key_off(uint32_t voice_mask)
{
    SPU_KEY_OFF1 = (uint16_t)voice_mask;
    SPU_KEY_OFF2 = (uint16_t)(voice_mask >> 16u);
}

static void key_on(uint32_t voice_mask)
{
    SPU_KEY_ON1 = (uint16_t)voice_mask;
    SPU_KEY_ON2 = (uint16_t)(voice_mask >> 16u);
}

static uint16_t scaled_volume(uint8_t volume, int8_t pan, int right)
{
    uint32_t scaled = ((uint32_t)volume * P3_PS1_AUDIO_MAX_VOLUME) / P3_AUDIO_VOLUME_MAX;
    int pan_value = (int)pan;

    if (pan_value < -127) {
        pan_value = -127;
    }
    if (right != 0 && pan_value < 0) {
        scaled = (scaled * (uint32_t)(127 + pan_value)) / 127u;
    } else if (right == 0 && pan_value > 0) {
        scaled = (scaled * (uint32_t)(127 - pan_value)) / 127u;
    }
    if (scaled > 0x3FFFu) {
        scaled = 0x3FFFu;
    }
    return (uint16_t)scaled;
}

void p3_ps1_audio_init(P3Ps1Audio *audio)
{
    if (audio == 0) {
        return;
    }

    memset(audio, 0, sizeof(*audio));
    audio->spu_start = P3_PS1_AUDIO_SPU_DATA_START;
    audio->spu_end = P3_PS1_AUDIO_SPU_DATA_START;
    audio->bank_bytes = P3_PS1_AUDIO_RESIDENT_BANK_BYTES;

    SpuInit();
    SpuSetCommonMasterVolume(0x3FFF, 0x3FFF);
    SpuSetCommonCDVolume(0, 0);
    key_off(0xFFFFFFu);
    audio->initialized = 1u;
}

void p3_ps1_audio_upload(P3Ps1Audio *audio)
{
    uint32_t spu_addr;
    uint32_t planned_bytes = 0u;
    size_t written;

    if (audio == 0 || audio->initialized == 0u) {
        return;
    }

    audio->uploaded = 0u;
    memset(audio->sample_loaded, 0, sizeof(audio->sample_loaded));

    for (uint8_t slot = 0u; slot < (uint8_t)P3_AUDIO_SFX_SLOT_COUNT; slot++) {
        const P3Ps1AudioResidentSample *sample = &p3_ps1_audio_resident_bank[slot];
        const char *expected_id = p3_audio_sfx_id_for_slot(slot);

        if (sample->id == 0 || expected_id == 0 ||
            strcmp(sample->id, expected_id) != 0 || sample->byte_count == 0u ||
            (sample->byte_count % 64u) != 0u || sample->sample_rate < 4000u ||
            sample->sample_rate > 44100u || sample->bank_offset != planned_bytes ||
            sample->byte_count > P3_PS1_AUDIO_RESIDENT_BANK_BYTES - planned_bytes) {
            audio->dropped_events++;
            return;
        }
        planned_bytes += sample->byte_count;
    }
    if (planned_bytes != P3_PS1_AUDIO_RESIDENT_BANK_BYTES ||
        P3_PS1_AUDIO_SPU_DATA_START > P3_PS1_AUDIO_SPU_RAM_BYTES ||
        planned_bytes > P3_PS1_AUDIO_SPU_RAM_BYTES - P3_PS1_AUDIO_SPU_DATA_START) {
        audio->dropped_events++;
        return;
    }

    if (SpuSetTransferMode(SPU_TRANSFER_BY_DMA) != SPU_TRANSFER_BY_DMA ||
        SpuSetTransferStartAddr(P3_PS1_AUDIO_SPU_DATA_START) !=
            P3_PS1_AUDIO_SPU_DATA_START) {
        audio->dropped_events++;
        return;
    }
    /* One descriptor prevents a later sample from being kicked while DMA4 is
     * still busy. The SDK's SPU status wait does not prove DMA4 completed. */
    written = SpuWrite(p3_ps1_audio_bank_words, P3_PS1_AUDIO_RESIDENT_BANK_BYTES);
    if (!wait_for_spu_dma() || written != P3_PS1_AUDIO_RESIDENT_BANK_BYTES ||
        SpuIsTransferCompleted(SPU_TRANSFER_WAIT) == 0) {
        audio->dropped_events++;
        return;
    }

    spu_addr = P3_PS1_AUDIO_SPU_DATA_START;
    for (uint8_t slot = 0u; slot < (uint8_t)P3_AUDIO_SFX_SLOT_COUNT; slot++) {
        const P3Ps1AudioResidentSample *sample = &p3_ps1_audio_resident_bank[slot];

        audio->sample_spu_addr[slot] = spu_addr;
        audio->sample_pitch[slot] = getSPUSampleRate(sample->sample_rate);
        audio->sample_loaded[slot] = 1u;
        spu_addr += sample->byte_count;
    }

    audio->spu_end = spu_addr;
    audio->bank_bytes = (uint32_t)(spu_addr - P3_PS1_AUDIO_SPU_DATA_START);
    audio->uploaded = 1u;
}

void p3_ps1_audio_play_slot(P3Ps1Audio *audio, uint8_t slot, uint8_t volume, int8_t pan)
{
    uint32_t voice_mask;
    uint8_t voice;

    if (audio == 0 || audio->initialized == 0u || audio->uploaded == 0u ||
        slot >= (uint8_t)P3_AUDIO_SFX_SLOT_COUNT || audio->sample_loaded[slot] == 0u) {
        if (audio != 0) {
            audio->dropped_events++;
        }
        return;
    }

    voice = audio->next_voice;
    audio->next_voice = (uint8_t)((audio->next_voice + 1u) % P3_PS1_AUDIO_VOICE_COUNT);
    voice_mask = 1u << voice;

    key_off(voice_mask);
    SPU_CH_FREQ(voice) = audio->sample_pitch[slot];
    SPU_CH_ADDR(voice) = getSPUAddr(audio->sample_spu_addr[slot]);
    SPU_CH_VOL_L(voice) = scaled_volume(volume, pan, 0);
    SPU_CH_VOL_R(voice) = scaled_volume(volume, pan, 1);
    SPU_CH_ADSR1(voice) = 0x00FFu;
    SPU_CH_ADSR2(voice) = 0x0000u;
    key_on(voice_mask);
    audio->played_events++;
}

void p3_ps1_audio_play_list(P3Ps1Audio *audio, const P3AudioList *list)
{
    if (audio == 0 || list == 0) {
        return;
    }

    for (uint32_t i = 0u; i < list->count; i++) {
        const P3AudioEvent *event = &list->events[i];
        uint8_t slot;

        if (event->type != P3_AUDIO_SFX) {
            audio->dropped_events++;
            continue;
        }
        slot = p3_audio_sfx_slot_for_id(event->id);
        if (slot == P3_AUDIO_SFX_SLOT_INVALID) {
            audio->dropped_events++;
            continue;
        }
        p3_ps1_audio_play_slot(audio, slot, event->volume, event->pan);
    }
}

uint32_t p3_ps1_audio_resident_bank_bytes(void)
{
    return P3_PS1_AUDIO_RESIDENT_BANK_BYTES;
}
