#include "p3_ps1_music.h"

#include "p3_ps1_cd.h"
#include "p3_runner.h"

#include <stdio.h>
#include <string.h>
#include <psxapi.h>
#include <psxcd.h>
#include <psxspu.h>

#define P3_PS1_MUSIC_IDLE_POLLS 4096u
#define P3_PS1_MUSIC_SPU_CD_VOLUME 0x3000
#define P3_PS1_MUSIC_SPU_CD_ENABLE 0x0001u
#define P3_PS1_MUSIC_XA_AUDIO 0x04u
#define P3_PS1_MUSIC_XA_FILE_PATH "\\ZOOMIES.XA;1"

typedef struct P3Ps1XaHeader {
    uint8_t file;
    uint8_t channel;
    uint8_t submode;
    uint8_t coding_info;
} P3Ps1XaHeader;

typedef struct P3Ps1XaSector {
    CdlLOC pos;
    P3Ps1XaHeader xa_header[2];
    uint8_t data[2048];
    uint32_t edc;
    uint8_t ecc[276];
} P3Ps1XaSector;

static P3Ps1XaSector p3_ps1_music_sector;
static CdlLOC p3_ps1_music_xa_loc;
static volatile uint32_t p3_ps1_music_loop_count;
static volatile uint8_t p3_ps1_music_streaming;

static void music_ready_callback(CdlIntrResult result, uint8_t *data)
{
    (void)data;
    if (result != CdlDataReady || p3_ps1_music_streaming == 0u) {
        return;
    }

    CdGetSector(&p3_ps1_music_sector, sizeof(p3_ps1_music_sector) / sizeof(uint32_t));
    if ((p3_ps1_music_sector.xa_header[0].submode & P3_PS1_MUSIC_XA_AUDIO) == 0u) {
        CdControlF(CdlReadS, &p3_ps1_music_xa_loc);
        p3_ps1_music_loop_count++;
    }
}

uint8_t p3_ps1_music_channel_for_fidelity(uint8_t fidelity)
{
    if (fidelity >= P3_RUN_MAX_FIDELITY) {
        return P3_PS1_MUSIC_CHANNEL_GFX4;
    }
    if (fidelity == 3u) {
        return P3_PS1_MUSIC_CHANNEL_GFX3;
    }
    if (fidelity == 2u) {
        return P3_PS1_MUSIC_CHANNEL_GFX2;
    }
    return P3_PS1_MUSIC_CHANNEL_GFX1;
}

const char *p3_ps1_music_channel_name(uint8_t channel)
{
    switch (channel) {
    case P3_PS1_MUSIC_CHANNEL_GFX4: return "GFX4 SOLACE";
    case P3_PS1_MUSIC_CHANNEL_GFX3: return "GFX3 PORCUPINE RAG";
    case P3_PS1_MUSIC_CHANNEL_GFX2: return "GFX2 BLACK AND WHITE RAG";
    case P3_PS1_MUSIC_CHANNEL_GFX1: return "GFX1 KITTEN ON THE KEYS";
    default: return "UNKNOWN";
    }
}

static int wait_idle(P3Ps1Music *music)
{
    if (!p3_ps1_cd_wait_idle(P3_PS1_MUSIC_IDLE_POLLS)) {
        music->last_error = P3_PS1_MUSIC_ERROR_CD_BUSY;
        music->failed_commands++;
        return 0;
    }
    return 1;
}

static int issue_filter(P3Ps1Music *music, uint8_t channel)
{
    CdlFILTER filter;

    if (music == 0 || music->initialized == 0u) {
        return 0;
    }

    filter.file = P3_PS1_MUSIC_XA_FILE;
    filter.chan = channel;
    filter.pad = 0u;
    if (CdControl(CdlSetfilter, &filter, 0) <= 0) {
        music->last_error = P3_PS1_MUSIC_ERROR_CD_COMMAND;
        music->failed_commands++;
        return 0;
    }

    music->current_channel = channel;
    music->desired_channel = channel;
    music->filter_changes++;

    printf("XA filter channel %u %s\n", (unsigned)channel, p3_ps1_music_channel_name(channel));
    return 1;
}

void p3_ps1_music_init(P3Ps1Music *music)
{
    uint8_t mode;
    CdlATV mix;
    CdlFILE file;
    uint8_t initial_channel;

    if (music == 0) {
        return;
    }

    memset(music, 0, sizeof(*music));
    p3_ps1_music_streaming = 0u;
    p3_ps1_music_loop_count = 0u;

    if (!p3_ps1_cd_init()) {
        music->last_error = P3_PS1_MUSIC_ERROR_CD_INIT;
        music->failed_commands++;
        printf("XA init failed: CdInit\n");
        return;
    }

    if (CdSearchFile(&file, P3_PS1_MUSIC_XA_FILE_PATH) == 0) {
        music->last_error = P3_PS1_MUSIC_ERROR_XA_NOT_FOUND;
        music->failed_commands++;
        printf("XA init failed: missing %s\n", P3_PS1_MUSIC_XA_FILE_PATH);
        return;
    }
    p3_ps1_music_xa_loc = file.pos;

    SPU_CTRL |= P3_PS1_MUSIC_SPU_CD_ENABLE;
    SpuSetCommonCDVolume(P3_PS1_MUSIC_SPU_CD_VOLUME, P3_PS1_MUSIC_SPU_CD_VOLUME);
    mix.val0 = 128u;
    mix.val1 = 0u;
    mix.val2 = 128u;
    mix.val3 = 0u;
    CdMix(&mix);

    EnterCriticalSection();
    CdReadyCallback(music_ready_callback);
    ExitCriticalSection();

    mode = (uint8_t)(CdlModeSpeed | CdlModeRT | CdlModeSF);
    if (!wait_idle(music) || CdControl(CdlSetmode, &mode, 0) <= 0) {
        music->last_error = P3_PS1_MUSIC_ERROR_CD_COMMAND;
        music->failed_commands++;
        printf("XA init failed: Setmode\n");
        return;
    }
    if (!wait_idle(music) || CdControl(CdlDemute, 0, 0) <= 0) {
        music->last_error = P3_PS1_MUSIC_ERROR_CD_COMMAND;
        music->failed_commands++;
        printf("XA init failed: Demute\n");
        return;
    }

    music->initialized = 1u;
    music->last_error = P3_PS1_MUSIC_OK;
    initial_channel = P3_PS1_MUSIC_CHANNEL_GFX4;
    if (!issue_filter(music, initial_channel)) {
        return;
    }
    if (!wait_idle(music) || CdControl(CdlReadS, &p3_ps1_music_xa_loc, 0) <= 0) {
        music->last_error = P3_PS1_MUSIC_ERROR_CD_COMMAND;
        music->failed_commands++;
        printf("XA init failed: ReadS\n");
        return;
    }
    p3_ps1_music_streaming = 1u;
    music->play_requests++;
    printf(
        "XA init ok lba=%ld size=%ld channel=%u\n",
        (long)CdPosToInt(&file.pos),
        (long)file.size,
        (unsigned)initial_channel
    );
}

void p3_ps1_music_update_for_fidelity(P3Ps1Music *music, uint8_t fidelity)
{
    uint32_t loop_count;
    uint8_t channel;

    if (music == 0 || music->initialized == 0u) {
        return;
    }

    channel = p3_ps1_music_channel_for_fidelity(fidelity);
    if (channel != music->desired_channel || channel != music->current_channel) {
        (void)issue_filter(music, channel);
    }

    loop_count = p3_ps1_music_loop_count;
    if (loop_count != music->loop_restarts) {
        music->loop_restarts = loop_count;
    }
}
