#include "p3_ps1_audio.h"

#include <stddef.h>
#include <string.h>
#include <psxspu.h>

#define P3_PS1_AUDIO_WORD(b0, b1, b2, b3) \
    ((uint32_t)(b0) | ((uint32_t)(b1) << 8u) | ((uint32_t)(b2) << 16u) | ((uint32_t)(b3) << 24u))
#define P3_PS1_AUDIO_BLOCK(control, flags, b) \
    P3_PS1_AUDIO_WORD((control), (flags), (b), (b)), \
    P3_PS1_AUDIO_WORD((b), (b), (b), (b)), \
    P3_PS1_AUDIO_WORD((b), (b), (b), (b)), \
    P3_PS1_AUDIO_WORD((b), (b), (b), (b))
#define P3_PS1_AUDIO_END_BLOCK \
    P3_PS1_AUDIO_WORD(0x00u, 0x07u, 0x00u, 0x00u), \
    P3_PS1_AUDIO_WORD(0x00u, 0x00u, 0x00u, 0x00u), \
    P3_PS1_AUDIO_WORD(0x00u, 0x00u, 0x00u, 0x00u), \
    P3_PS1_AUDIO_WORD(0x00u, 0x00u, 0x00u, 0x00u)

typedef char P3Ps1AudioBankSizeCheck[
    (P3_PS1_AUDIO_RESIDENT_BANK_BYTES == P3_AUDIO_SFX_SLOT_COUNT * P3_PS1_AUDIO_SAMPLE_BYTES) ? 1 : -1
];

typedef struct P3Ps1AudioResidentSample {
    const uint32_t *words;
    uint16_t byte_count;
    uint16_t sample_rate;
} P3Ps1AudioResidentSample;

static const uint32_t sample_click_high[] = {
    P3_PS1_AUDIO_BLOCK(0x0Cu, 0x00u, 0x22u),
    P3_PS1_AUDIO_BLOCK(0x0Cu, 0x00u, 0x77u),
    P3_PS1_AUDIO_BLOCK(0x0Cu, 0x00u, 0x88u),
    P3_PS1_AUDIO_END_BLOCK
};

static const uint32_t sample_click_low[] = {
    P3_PS1_AUDIO_BLOCK(0x0Du, 0x00u, 0x11u),
    P3_PS1_AUDIO_BLOCK(0x0Du, 0x00u, 0x66u),
    P3_PS1_AUDIO_BLOCK(0x0Du, 0x00u, 0x99u),
    P3_PS1_AUDIO_END_BLOCK
};

static const uint32_t sample_pop[] = {
    P3_PS1_AUDIO_BLOCK(0x0Cu, 0x00u, 0x33u),
    P3_PS1_AUDIO_BLOCK(0x0Cu, 0x00u, 0x55u),
    P3_PS1_AUDIO_BLOCK(0x0Cu, 0x00u, 0xAAu),
    P3_PS1_AUDIO_END_BLOCK
};

static const uint32_t sample_thud[] = {
    P3_PS1_AUDIO_BLOCK(0x0Eu, 0x00u, 0x11u),
    P3_PS1_AUDIO_BLOCK(0x0Eu, 0x00u, 0x44u),
    P3_PS1_AUDIO_BLOCK(0x0Eu, 0x00u, 0xCCu),
    P3_PS1_AUDIO_END_BLOCK
};

typedef char P3Ps1AudioClickHighSizeCheck[(sizeof(sample_click_high) == P3_PS1_AUDIO_SAMPLE_BYTES) ? 1 : -1];
typedef char P3Ps1AudioClickLowSizeCheck[(sizeof(sample_click_low) == P3_PS1_AUDIO_SAMPLE_BYTES) ? 1 : -1];
typedef char P3Ps1AudioPopSizeCheck[(sizeof(sample_pop) == P3_PS1_AUDIO_SAMPLE_BYTES) ? 1 : -1];
typedef char P3Ps1AudioThudSizeCheck[(sizeof(sample_thud) == P3_PS1_AUDIO_SAMPLE_BYTES) ? 1 : -1];

static const P3Ps1AudioResidentSample resident_bank[P3_AUDIO_SFX_SLOT_COUNT] = {
    {sample_click_high, P3_PS1_AUDIO_SAMPLE_BYTES, 14000u},
    {sample_pop, P3_PS1_AUDIO_SAMPLE_BYTES, 16000u},
    {sample_click_low, P3_PS1_AUDIO_SAMPLE_BYTES, 9000u},
    {sample_pop, P3_PS1_AUDIO_SAMPLE_BYTES, 15000u},
    {sample_click_high, P3_PS1_AUDIO_SAMPLE_BYTES, 12000u},
    {sample_thud, P3_PS1_AUDIO_SAMPLE_BYTES, 8000u},
    {sample_thud, P3_PS1_AUDIO_SAMPLE_BYTES, 7000u},
    {sample_pop, P3_PS1_AUDIO_SAMPLE_BYTES, 18000u},
};

static uint32_t align_spu_dma(uint32_t value)
{
    return (value + 63u) & ~63u;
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
    uint8_t loaded_count = 0u;

    if (audio == 0 || audio->initialized == 0u) {
        return;
    }

    spu_addr = P3_PS1_AUDIO_SPU_DATA_START;
    for (uint8_t slot = 0u; slot < (uint8_t)P3_AUDIO_SFX_SLOT_COUNT; slot++) {
        const P3Ps1AudioResidentSample *sample = &resident_bank[slot];
        uint32_t byte_count = align_spu_dma(sample->byte_count);

        if (sample->words == 0 || sample->byte_count != P3_PS1_AUDIO_SAMPLE_BYTES) {
            audio->dropped_events++;
            break;
        }
        if (spu_addr + byte_count > P3_PS1_AUDIO_SPU_RAM_BYTES) {
            audio->dropped_events++;
            break;
        }

        SpuSetTransferMode(SPU_TRANSFER_BY_DMA);
        SpuSetTransferStartAddr(spu_addr);
        SpuWrite(sample->words, byte_count);
        SpuIsTransferCompleted(SPU_TRANSFER_WAIT);

        audio->sample_spu_addr[slot] = spu_addr;
        audio->sample_pitch[slot] = getSPUSampleRate(sample->sample_rate);
        audio->sample_loaded[slot] = 1u;
        spu_addr += byte_count;
        loaded_count++;
    }

    audio->spu_end = spu_addr;
    audio->bank_bytes = (uint32_t)(spu_addr - P3_PS1_AUDIO_SPU_DATA_START);
    audio->uploaded = loaded_count == (uint8_t)P3_AUDIO_SFX_SLOT_COUNT ? 1u : 0u;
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
