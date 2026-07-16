#include "p3_ps1_music.h"

#include "p3_ps1_cd.h"
#include "p3_runner.h"
#include "p3_runner_shell.h"

#include <string.h>
#include <psxapi.h>
#include <psxcd.h>
#include <psxspu.h>

#ifndef P3_PS1_MUSIC_DEBUG
#define P3_PS1_MUSIC_DEBUG 0
#endif

#if P3_PS1_MUSIC_DEBUG
#include <stdio.h>
#define MUSIC_LOG(...) printf(__VA_ARGS__)
#else
#define MUSIC_LOG(...) ((void)0)
#endif

#define P3_PS1_MUSIC_STARTUP_RETRY_FRAMES 60u
#define P3_PS1_MUSIC_RESTART_RETRY_FRAMES 6u
#define P3_PS1_MUSIC_MONITOR_REARM_FRAMES 40u
#define P3_PS1_MUSIC_SPU_CD_VOLUME_NORMAL 0x3000
#define P3_PS1_MUSIC_SPU_CD_VOLUME_DUCKED 0x1100
#define P3_PS1_MUSIC_DUCK_RELEASE_FRAMES 9u
#define P3_PS1_MUSIC_SPU_CD_ENABLE 0x0001u
#define P3_PS1_MUSIC_DATA_SECTOR_WORDS (2048u / sizeof(uint32_t))
#define P3_PS1_MUSIC_COMMAND_RESULT_BYTES 8u
#define P3_PS1_MUSIC_XA_FILE_PATH "\\ZOOMIES.XA;1"
#define P3_PS1_MUSIC_CD_MODE ((uint8_t)(CdlModeSpeed | CdlModeRT | CdlModeSF))

/*
 * ZOOMIES.XA is authored as XA audio followed by non-audio sentinel sectors.
 * CdlModeSize is deliberately clear, so any sector delivered to the CPU is a
 * 2048-byte sentinel. This avoids interpreting a 2340-byte XA header without
 * explicitly enabling full-sector delivery.
 */
static uint32_t p3_ps1_music_data_sector[P3_PS1_MUSIC_DATA_SECTOR_WORDS];

/* CdControlB() result writes happen in the CD IRQ and must never target a
 * caller's stack. Commands are serialized on the main thread, so one static
 * buffer is sufficient. */
static uint8_t p3_ps1_music_command_result[P3_PS1_MUSIC_COMMAND_RESULT_BYTES];
static CdlLOC p3_ps1_music_xa_loc;

static volatile uint32_t p3_ps1_music_restart_latches;
static volatile uint8_t p3_ps1_music_monitor_armed;
static volatile uint8_t p3_ps1_music_read_active;
static volatile uint8_t p3_ps1_music_restart_pending;
static volatile uint8_t p3_ps1_music_restart_needs_recovery;
static volatile uint8_t p3_ps1_music_restart_needs_backoff;
static volatile uint8_t p3_ps1_music_command_in_flight;
static volatile uint8_t p3_ps1_music_command_disk_error;
static volatile uint8_t p3_ps1_music_command_result_stolen;

static void latch_restart_unlocked(uint8_t needs_recovery, uint8_t needs_backoff)
{
    p3_ps1_music_monitor_armed = 0u;
    p3_ps1_music_read_active = 0u;
    if (p3_ps1_music_restart_pending == 0u) {
        p3_ps1_music_restart_pending = 1u;
        p3_ps1_music_restart_latches++;
    }
    if (needs_recovery != 0u) {
        p3_ps1_music_restart_needs_recovery = 1u;
    }
    if (needs_backoff != 0u) {
        p3_ps1_music_restart_needs_backoff = 1u;
    }
}

static void request_controller_recovery(void)
{
    EnterCriticalSection();
    latch_restart_unlocked(1u, 1u);
    ExitCriticalSection();
}

static void monitor_reset(void)
{
    EnterCriticalSection();
    p3_ps1_music_monitor_armed = 0u;
    p3_ps1_music_read_active = 0u;
    p3_ps1_music_restart_pending = 0u;
    p3_ps1_music_restart_needs_recovery = 0u;
    p3_ps1_music_restart_needs_backoff = 0u;
    p3_ps1_music_restart_latches = 0u;
    p3_ps1_music_command_in_flight = 0u;
    p3_ps1_music_command_disk_error = 0u;
    p3_ps1_music_command_result_stolen = 0u;
    ExitCriticalSection();
}

static void monitor_prepare_read(void)
{
    EnterCriticalSection();
    p3_ps1_music_restart_pending = 0u;
    p3_ps1_music_restart_needs_recovery = 0u;
    p3_ps1_music_restart_needs_backoff = 0u;
    p3_ps1_music_monitor_armed = 0u;
    p3_ps1_music_read_active = 1u;
    ExitCriticalSection();
}

static void monitor_cancel_read(uint8_t retry)
{
    EnterCriticalSection();
    p3_ps1_music_monitor_armed = 0u;
    p3_ps1_music_read_active = 0u;
    if (retry != 0u) {
        latch_restart_unlocked(1u, 1u);
    } else {
        p3_ps1_music_restart_pending = 0u;
        p3_ps1_music_restart_needs_recovery = 0u;
        p3_ps1_music_restart_needs_backoff = 0u;
    }
    ExitCriticalSection();
}

static void music_ready_callback(CdlIntrResult result, uint8_t *data)
{
    (void)data;

    if (result == CdlDataReady) {
        if (p3_ps1_music_command_in_flight != 0u) {
            p3_ps1_music_command_result_stolen = 1u;
        }

        /* Always drain the controller buffer, including late tail sentinels
         * received while a new read's loop monitor is deliberately disarmed. */
        CdGetSector(p3_ps1_music_data_sector, (int)P3_PS1_MUSIC_DATA_SECTOR_WORDS);
        if (p3_ps1_music_monitor_armed != 0u) {
            latch_restart_unlocked(0u, 0u);
        }
        return;
    }

    if (result != CdlDiskError) {
        return;
    }
    if (p3_ps1_music_command_in_flight != 0u) {
        p3_ps1_music_command_disk_error = 1u;
    }
    if (p3_ps1_music_read_active != 0u) {
        /* Disk errors remain actionable during the post-ReadS sentinel delay. */
        latch_restart_unlocked(1u, 1u);
    }
}

static void music_autopause_callback(CdlIntrResult result, uint8_t *data)
{
    (void)data;

    if (result != CdlDataEnd) {
        return;
    }
    if (p3_ps1_music_command_in_flight != 0u) {
        p3_ps1_music_command_result_stolen = 1u;
    }
    if (
        p3_ps1_music_monitor_armed != 0u &&
        p3_ps1_music_read_active != 0u
    ) {
        /* INT4 is the fallback when an authored DataReady sentinel is missed.
         * Ignore it during the post-restart delay just like a late sentinel. */
        latch_restart_unlocked(0u, 0u);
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

uint8_t p3_ps1_music_fidelity_for_shell_state(uint8_t shell_state, uint8_t runner_fidelity)
{
    if (
        shell_state == P3RS_PLAYING ||
        shell_state == P3RS_PAUSED ||
        shell_state == P3RS_RESULT
    ) {
        return runner_fidelity;
    }
    return P3_RUN_MAX_FIDELITY;
}

const char *p3_ps1_music_channel_name(uint8_t channel)
{
    switch (channel) {
    case P3_PS1_MUSIC_CHANNEL_GFX4: return "GFX4 JUMP SLIDE RACE";
    case P3_PS1_MUSIC_CHANNEL_GFX3: return "GFX3 SHINY TECH";
    case P3_PS1_MUSIC_CHANNEL_GFX2: return "GFX2 CYBER RUNNER";
    case P3_PS1_MUSIC_CHANNEL_GFX1: return "GFX1 MALT SHOP BOP";
    default: return "UNKNOWN";
    }
}

static void record_error(P3Ps1Music *music, P3Ps1MusicError error)
{
    music->last_error = (uint8_t)error;
    music->failed_commands++;
}

/*
 * CdControl() can report success when INT5 cleared its acknowledge wait, while
 * CdSync() remains stuck on the resulting DiskError. CdControlB() plus the
 * callback's in-flight INT5 latch and CdStatus() close that ambiguity.
 *
 * DataReady and DataEnd events can consume libpsn00b's single global result
 * pointer. Live streaming commands therefore use status/latch validation only.
 * Commands in startup/recovery additionally require an untouched initialized
 * response.
 */
static int checked_command(
    P3Ps1Music *music,
    CdlCommand command,
    const void *parameter,
    uint8_t require_response
)
{
    int issued;
    uint8_t command_disk_error;
    uint8_t command_result_stolen;
    uint8_t status;

    memset(p3_ps1_music_command_result, 0xff, sizeof(p3_ps1_music_command_result));

    EnterCriticalSection();
    p3_ps1_music_command_disk_error = 0u;
    p3_ps1_music_command_result_stolen = 0u;
    p3_ps1_music_command_in_flight = 1u;
    ExitCriticalSection();

    issued = CdControlB(command, parameter, p3_ps1_music_command_result);
    status = (uint8_t)CdStatus();

    EnterCriticalSection();
    command_disk_error = p3_ps1_music_command_disk_error;
    command_result_stolen = p3_ps1_music_command_result_stolen;
    p3_ps1_music_command_in_flight = 0u;
    ExitCriticalSection();

    if (
        issued <= 0 ||
        command_disk_error != 0u ||
        (status & CdlStatError) != 0u ||
        (
            require_response != 0u &&
            (
                command_result_stolen != 0u ||
                (p3_ps1_music_command_result[0] & CdlStatError) != 0u
            )
        )
    ) {
        record_error(music, P3_PS1_MUSIC_ERROR_CD_COMMAND);
        MUSIC_LOG("XA command 0x%02x failed status=0x%02x\n", (unsigned)command, (unsigned)status);
        return 0;
    }
    return 1;
}

static void set_output_volume(P3Ps1Music *music, uint16_t volume, uint8_t volume_state)
{
    if (music->volume_state == volume_state && music->output_volume == volume) {
        return;
    }
    SpuSetCommonCDVolume((int16_t)volume, (int16_t)volume);
    music->output_volume = volume;
    music->volume_state = volume_state;
}

static int verify_parameters(P3Ps1Music *music, uint8_t channel)
{
    if (!checked_command(music, CdlGetparam, 0, 1u)) {
        return 0;
    }
    if (
        p3_ps1_music_command_result[1] != P3_PS1_MUSIC_CD_MODE ||
        p3_ps1_music_command_result[3] != P3_PS1_MUSIC_XA_FILE ||
        p3_ps1_music_command_result[4] != channel
    ) {
        record_error(music, P3_PS1_MUSIC_ERROR_CD_COMMAND);
        MUSIC_LOG("XA Getparam mismatch channel=%u\n", (unsigned)channel);
        return 0;
    }
    return 1;
}

static int issue_filter(P3Ps1Music *music, uint8_t channel, uint8_t verify_with_getparam)
{
    CdlFILTER filter;

    if (channel > P3_PS1_MUSIC_CHANNEL_GFX1) {
        record_error(music, P3_PS1_MUSIC_ERROR_CD_COMMAND);
        return 0;
    }

    filter.file = P3_PS1_MUSIC_XA_FILE;
    filter.chan = channel;
    filter.pad = 0u;
    if (!checked_command(music, CdlSetfilter, &filter, verify_with_getparam)) {
        return 0;
    }
    if (verify_with_getparam != 0u && !verify_parameters(music, channel)) {
        return 0;
    }

    /* Applied means command/status verification completed; it is not an
     * observation of the decoder's audible output. */
    music->applied_channel = channel;
    music->filter_changes++;
    music->last_error = P3_PS1_MUSIC_OK;
    MUSIC_LOG("XA filter channel %u %s\n", (unsigned)channel, p3_ps1_music_channel_name(channel));
    return 1;
}

static int configure_controller(P3Ps1Music *music)
{
    uint8_t mode = P3_PS1_MUSIC_CD_MODE;

    if (!checked_command(music, CdlSetmode, &mode, 1u)) {
        return 0;
    }
    if (!checked_command(music, CdlDemute, 0, 1u)) {
        return 0;
    }
    return issue_filter(music, music->requested_channel, 1u);
}

static int recover_controller(P3Ps1Music *music)
{
    /* Do not call p3_ps1_cd_wait_idle() here: a prior INT5 leaves CdSync at a
     * stale DiskError until a new checked command, specifically this Nop,
     * advances controller status. */
    if (!checked_command(music, CdlNop, 0, 1u)) {
        return 0;
    }
    return configure_controller(music);
}

static int issue_read(P3Ps1Music *music, uint8_t retry_on_failure)
{
    /* Passing a location to ReadS makes libpsn00b expand it into two commands.
     * Keep Setloc and ReadS explicit so each acknowledgement is checked. */
    if (!checked_command(music, CdlSetloc, &p3_ps1_music_xa_loc, 0u)) {
        monitor_cancel_read(retry_on_failure);
        return 0;
    }

    monitor_prepare_read();
    if (!checked_command(music, CdlReadS, 0, 0u)) {
        monitor_cancel_read(retry_on_failure);
        return 0;
    }
    if (p3_ps1_music_restart_pending != 0u) {
        record_error(music, P3_PS1_MUSIC_ERROR_CD_COMMAND);
        monitor_cancel_read(retry_on_failure);
        return 0;
    }

    music->monitor_arm_delay = P3_PS1_MUSIC_MONITOR_REARM_FRAMES;
    music->play_requests++;
    music->last_error = P3_PS1_MUSIC_OK;
    return 1;
}

static void update_monitor(P3Ps1Music *music)
{
    if (music->monitor_arm_delay == 0u) {
        return;
    }

    music->monitor_arm_delay--;
    if (
        music->monitor_arm_delay == 0u &&
        p3_ps1_music_read_active != 0u &&
        p3_ps1_music_restart_pending == 0u
    ) {
        p3_ps1_music_monitor_armed = 1u;
    }
}

static int try_startup(P3Ps1Music *music)
{
    CdlATV mix;
    CdlFILE file;

    if (!p3_ps1_cd_init()) {
        record_error(music, P3_PS1_MUSIC_ERROR_CD_INIT);
        MUSIC_LOG("XA init failed: CdInit\n");
        return 0;
    }

    /* This also clears stale INT5/CdSync state left by a prior startup attempt. */
    if (!checked_command(music, CdlNop, 0, 1u)) {
        MUSIC_LOG("XA init failed: Nop\n");
        return 0;
    }

    if (CdSearchFile(&file, P3_PS1_MUSIC_XA_FILE_PATH) == 0) {
        record_error(music, P3_PS1_MUSIC_ERROR_XA_NOT_FOUND);
        MUSIC_LOG("XA init failed: missing %s\n", P3_PS1_MUSIC_XA_FILE_PATH);
        return 0;
    }
    p3_ps1_music_xa_loc = file.pos;

    SPU_CTRL |= P3_PS1_MUSIC_SPU_CD_ENABLE;
    set_output_volume(music, 0u, P3_PS1_MUSIC_VOLUME_MUTED);
    mix.val0 = 128u;
    mix.val1 = 0u;
    mix.val2 = 128u;
    mix.val3 = 0u;
    (void)CdMix(&mix);

    CdReadyCallback(music_ready_callback);
    CdAutoPauseCallback(music_autopause_callback);

    if (!configure_controller(music)) {
        MUSIC_LOG("XA init failed: controller configuration\n");
        return 0;
    }
    if (!issue_read(music, 0u)) {
        MUSIC_LOG("XA init failed: ReadS\n");
        return 0;
    }

    music->initialized = 1u;
    music->startup_retry_delay = 0u;
    if (music->duck_requested != 0u) {
        set_output_volume(
            music,
            P3_PS1_MUSIC_SPU_CD_VOLUME_DUCKED,
            P3_PS1_MUSIC_VOLUME_DUCKED
        );
    } else {
        set_output_volume(
            music,
            P3_PS1_MUSIC_SPU_CD_VOLUME_NORMAL,
            P3_PS1_MUSIC_VOLUME_NORMAL
        );
    }
    music->last_error = P3_PS1_MUSIC_OK;
    MUSIC_LOG(
        "XA init ok lba=%ld size=%ld channel=%u\n",
        (long)CdPosToInt(&file.pos),
        (long)file.size,
        (unsigned)music->applied_channel
    );
    return 1;
}

static int try_restart(P3Ps1Music *music)
{
    uint8_t needs_recovery = p3_ps1_music_restart_needs_recovery;

    if (p3_ps1_music_restart_pending == 0u) {
        return 1;
    }
    if (needs_recovery != 0u && !recover_controller(music)) {
        return 0;
    }
    if (!issue_read(music, 1u)) {
        return 0;
    }

    music->restart_retry_delay = 0u;
    music->loop_restarts++;
    MUSIC_LOG("XA loop restart %lu\n", (unsigned long)music->loop_restarts);
    return 1;
}

void p3_ps1_music_init(P3Ps1Music *music)
{
    if (music == 0) {
        return;
    }

    memset(music, 0, sizeof(*music));
    music->applied_channel = P3_PS1_MUSIC_CHANNEL_INVALID;
    music->requested_channel = P3_PS1_MUSIC_CHANNEL_GFX4;
    music->volume_state = P3_PS1_MUSIC_VOLUME_UNKNOWN;
    music->output_volume = 0xffffu;
    monitor_reset();
    if (!try_startup(music)) {
        music->startup_retry_delay = P3_PS1_MUSIC_STARTUP_RETRY_FRAMES;
    }
}

void p3_ps1_music_set_takeover_duck(P3Ps1Music *music, uint8_t ducked)
{
    uint16_t next_volume;
    uint16_t remaining;

    if (music == 0) {
        return;
    }
    music->duck_requested = ducked != 0u ? 1u : 0u;
    if (music->initialized == 0u) {
        return;
    }
    if (music->duck_requested != 0u) {
        music->duck_release_frames = 0u;
        set_output_volume(
            music,
            P3_PS1_MUSIC_SPU_CD_VOLUME_DUCKED,
            P3_PS1_MUSIC_VOLUME_DUCKED
        );
        return;
    }
    if (music->volume_state == P3_PS1_MUSIC_VOLUME_NORMAL) {
        return;
    }
    if (music->volume_state != P3_PS1_MUSIC_VOLUME_RELEASING) {
        music->duck_release_frames = P3_PS1_MUSIC_DUCK_RELEASE_FRAMES;
    }
    remaining = music->duck_release_frames;
    if (remaining == 0u || music->output_volume >= P3_PS1_MUSIC_SPU_CD_VOLUME_NORMAL) {
        music->duck_release_frames = 0u;
        set_output_volume(
            music,
            P3_PS1_MUSIC_SPU_CD_VOLUME_NORMAL,
            P3_PS1_MUSIC_VOLUME_NORMAL
        );
        return;
    }

    next_volume = (uint16_t)(
        music->output_volume +
        (P3_PS1_MUSIC_SPU_CD_VOLUME_NORMAL - music->output_volume + remaining - 1u) /
            remaining
    );
    music->duck_release_frames--;
    set_output_volume(
        music,
        next_volume,
        music->duck_release_frames == 0u
            ? P3_PS1_MUSIC_VOLUME_NORMAL
            : P3_PS1_MUSIC_VOLUME_RELEASING
    );
}

void p3_ps1_music_update_for_fidelity(P3Ps1Music *music, uint8_t fidelity)
{
    if (music == 0) {
        return;
    }

    music->requested_channel = p3_ps1_music_channel_for_fidelity(fidelity);
    music->restart_requests = p3_ps1_music_restart_latches;
    update_monitor(music);

    if (music->initialized == 0u) {
        if (music->startup_retry_delay != 0u) {
            music->startup_retry_delay--;
            if (music->startup_retry_delay != 0u) {
                return;
            }
        }
        if (!try_startup(music)) {
            music->startup_retry_delay = P3_PS1_MUSIC_STARTUP_RETRY_FRAMES;
        }
        return;
    }

    /* A loop/error latch owns the controller until its read has restarted. */
    if (p3_ps1_music_restart_pending != 0u) {
        if (
            p3_ps1_music_restart_needs_backoff != 0u &&
            music->restart_retry_delay == 0u
        ) {
            p3_ps1_music_restart_needs_backoff = 0u;
            music->restart_retry_delay = P3_PS1_MUSIC_RESTART_RETRY_FRAMES;
        }
        if (music->restart_retry_delay != 0u) {
            music->restart_retry_delay--;
            if (music->restart_retry_delay != 0u) {
                return;
            }
        }
        if (!try_restart(music)) {
            music->restart_retry_delay = P3_PS1_MUSIC_RESTART_RETRY_FRAMES;
        }
        return;
    }

    if (music->requested_channel != music->applied_channel) {
        /* Narrow the IRQ window between the restart branch above and the live
         * command. If an IRQ lands after this check, checked_command() still
         * observes its status and the pending restart wins on the next update. */
        if (p3_ps1_music_restart_pending != 0u) {
            return;
        }
        /* PSn00bSDK supports changing the XA filter without interrupting the
         * active read. Keep gain steady: hard SPU volume steps create their own
         * audible pump and make an otherwise immediate switch feel compressed. */
        if (!issue_filter(music, music->requested_channel, 0u)) {
            request_controller_recovery();
        }
        return;
    }
}
