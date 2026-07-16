#include "p3_ps1_cd.h"
#include "p3_ps1_music.h"
#include "p3_runner_shell.h"

#include <stdio.h>
#include <string.h>
#include <psxcd.h>

#define TEST_MAX_EVENTS 256
#define TEST_CD_VOLUME_NORMAL 0x3000
#define TEST_CD_VOLUME_DUCKED 0x1100
#define TEST_DUCK_RELEASE_FRAMES 9
#define TEST_MUSIC_MODE (CdlModeSpeed | CdlModeRT | CdlModeSF)

typedef struct FakePs1 {
    int cd_init_result;
    int search_result;
    int wait_idle_result;
    int cd_init_calls;
    int search_calls;
    int wait_idle_calls;
    int control_calls[32];
    int command_history[TEST_MAX_EVENTS];
    int command_history_count;
    int filter_history[TEST_MAX_EVENTS];
    int filter_history_count;
    int volume_history[TEST_MAX_EVENTS];
    int volume_history_count;
    int get_sector_calls;
    int get_sector_words;
    int mix_calls;
    int critical_depth;
    int cd_status;
    int stale_disk_error;
    int status_error_command;
    int status_error_count;
    int return_failure_command;
    int return_failure_count;
    int data_ready_command;
    int data_ready_count;
    int data_end_command;
    int data_end_count;
    int getparam_mismatch_count;
    int read_s_nonnull_parameters;
    uint8_t configured_mode;
    uint8_t configured_file;
    uint8_t configured_channel;
    CdlCB ready_callback;
    CdlCB autopause_callback;
} FakePs1;

static FakePs1 fake;
static int failures;
uint16_t test_spu_ctrl;

#define EXPECT_TRUE(expr) do { \
    if (!(expr)) { \
        fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #expr); \
        failures++; \
    } \
} while (0)

#define EXPECT_EQ(actual, expected) do { \
    long actual_value = (long)(actual); \
    long expected_value = (long)(expected); \
    if (actual_value != expected_value) { \
        fprintf( \
            stderr, \
            "FAIL %s:%d: %s=%ld, expected %ld\n", \
            __FILE__, \
            __LINE__, \
            #actual, \
            actual_value, \
            expected_value \
        ); \
        failures++; \
    } \
} while (0)

static int consume_for_command(int command, int configured_command, int *count)
{
    if (command != configured_command || *count == 0) {
        return 0;
    }
    if (*count > 0) {
        (*count)--;
    }
    return 1;
}

static void fake_reset(void)
{
    memset(&fake, 0, sizeof(fake));
    fake.cd_init_result = 1;
    fake.search_result = 1;
    fake.wait_idle_result = 1;
    fake.cd_status = CdlStatStandby;
    fake.status_error_command = -1;
    fake.return_failure_command = -1;
    fake.data_ready_command = -1;
    fake.data_end_command = -1;
    fake.configured_file = P3_PS1_MUSIC_XA_FILE;
    test_spu_ctrl = 0u;
}

static void fake_clear_histories(void)
{
    memset(fake.command_history, 0, sizeof(fake.command_history));
    memset(fake.filter_history, 0, sizeof(fake.filter_history));
    memset(fake.volume_history, 0, sizeof(fake.volume_history));
    fake.command_history_count = 0;
    fake.filter_history_count = 0;
    fake.volume_history_count = 0;
}

static void expect_command_history(const int *commands, int count)
{
    int i;

    EXPECT_EQ(fake.command_history_count, count);
    for (i = 0; i < count && i < fake.command_history_count; i++) {
        EXPECT_EQ(fake.command_history[i], commands[i]);
    }
}

static void update_many(P3Ps1Music *music, uint8_t fidelity, int count)
{
    int i;
    for (i = 0; i < count; i++) {
        p3_ps1_music_update_for_fidelity(music, fidelity);
    }
}

int EnterCriticalSection(void)
{
    fake.critical_depth++;
    return fake.critical_depth;
}

void ExitCriticalSection(void)
{
    fake.critical_depth--;
}

int p3_ps1_cd_init(void)
{
    fake.cd_init_calls++;
    return fake.cd_init_result;
}

int p3_ps1_cd_wait_idle(uint32_t max_polls)
{
    EXPECT_TRUE(max_polls != 0u);
    fake.wait_idle_calls++;
    return fake.wait_idle_result;
}

static void fake_record_command(CdlCommand command, const void *parameter)
{
    if (fake.command_history_count < TEST_MAX_EVENTS) {
        fake.command_history[fake.command_history_count++] = (int)command;
    }
    if ((unsigned)command < (sizeof(fake.control_calls) / sizeof(fake.control_calls[0]))) {
        fake.control_calls[command]++;
    }

    if (command == CdlReadS && parameter != 0) {
        fake.read_s_nonnull_parameters++;
    }
    if (command == CdlSetloc) {
        EXPECT_TRUE(parameter != 0);
    }
    if (command == CdlSetfilter && parameter != 0 && fake.filter_history_count < TEST_MAX_EVENTS) {
        const CdlFILTER *filter = (const CdlFILTER *)parameter;
        fake.filter_history[fake.filter_history_count++] = filter->chan;
    }
}

int CdControlB(CdlCommand command, const void *parameter, uint8_t *result)
{
    uint8_t status;
    int data_ready;
    int data_end;

    fake_record_command(command, parameter);

    if (fake.stale_disk_error != 0 && command != CdlNop) {
        fake.cd_status = CdlStatError;
        if (result != 0) {
            result[0] = CdlStatError;
        }
        return 0;
    }
    if (command == CdlNop) {
        fake.stale_disk_error = 0;
    }

    if (consume_for_command((int)command, fake.return_failure_command, &fake.return_failure_count)) {
        return 0;
    }

    if (consume_for_command((int)command, fake.status_error_command, &fake.status_error_count)) {
        fake.cd_status = CdlStatError;
        fake.stale_disk_error = 1;
        if (result != 0) {
            result[0] = CdlStatError;
        }
        if (fake.ready_callback != 0) {
            fake.ready_callback(CdlDiskError, result);
        }
        /* Models CdControl() returning success because INT5 cleared the ack. */
        return 1;
    }

    data_ready = consume_for_command((int)command, fake.data_ready_command, &fake.data_ready_count);
    if (data_ready != 0 && fake.ready_callback != 0) {
        fake.ready_callback(CdlDataReady, result);
    }
    data_end = consume_for_command((int)command, fake.data_end_command, &fake.data_end_count);
    if (data_end != 0 && fake.autopause_callback != 0) {
        fake.autopause_callback(CdlDataEnd, result);
    }

    if (command == CdlSetmode && parameter != 0) {
        fake.configured_mode = *(const uint8_t *)parameter;
    } else if (command == CdlSetfilter && parameter != 0) {
        const CdlFILTER *filter = (const CdlFILTER *)parameter;
        fake.configured_file = filter->file;
        fake.configured_channel = filter->chan;
    }

    status = (command == CdlReadS) ? (uint8_t)(CdlStatStandby | CdlStatRead) : CdlStatStandby;
    fake.cd_status = status;

    /* An intervening DataReady/DataEnd consumes libpsn00b's global result pointer, so
     * the later command acknowledgement cannot populate this buffer. */
    if (result != 0 && data_ready == 0 && data_end == 0) {
        result[0] = status;
        if (command == CdlGetparam) {
            result[1] = fake.configured_mode;
            result[2] = 0u;
            result[3] = fake.configured_file;
            result[4] = fake.configured_channel;
            if (fake.getparam_mismatch_count != 0) {
                if (fake.getparam_mismatch_count > 0) {
                    fake.getparam_mismatch_count--;
                }
                result[4] = (uint8_t)((result[4] + 1u) & 3u);
            }
        }
    }
    return 1;
}

int CdStatus(void)
{
    return fake.cd_status;
}

int CdGetSector(void *madr, int size)
{
    fake.get_sector_calls++;
    fake.get_sector_words = size;
    memset(madr, 0, (size_t)size * sizeof(uint32_t));
    return 1;
}

int CdMix(const CdlATV *vol)
{
    EXPECT_TRUE(vol != 0);
    fake.mix_calls++;
    return 1;
}

int CdSearchFile(CdlFILE *file, const char *name)
{
    fake.search_calls++;
    EXPECT_TRUE(strcmp(name, "\\ZOOMIES.XA;1") == 0);
    if (fake.search_result == 0) {
        return 0;
    }
    memset(file, 0, sizeof(*file));
    file->pos.minute = 1u;
    file->size = 2336 * 100;
    return 1;
}

int CdPosToInt(CdlLOC *loc)
{
    return loc != 0 ? loc->minute : 0;
}

CdlCB CdReadyCallback(CdlCB func)
{
    CdlCB previous = fake.ready_callback;
    fake.ready_callback = func;
    return previous;
}

CdlCB CdAutoPauseCallback(CdlCB func)
{
    CdlCB previous = fake.autopause_callback;
    fake.autopause_callback = func;
    return previous;
}

void test_spu_set_common_cd_volume(int16_t left, int16_t right)
{
    EXPECT_EQ(left, right);
    if (fake.volume_history_count < TEST_MAX_EVENTS) {
        fake.volume_history[fake.volume_history_count++] = left;
    }
}

static void test_channel_and_shell_mapping(void)
{
    EXPECT_EQ(p3_ps1_music_channel_for_fidelity(4u), P3_PS1_MUSIC_CHANNEL_GFX4);
    EXPECT_EQ(p3_ps1_music_channel_for_fidelity(3u), P3_PS1_MUSIC_CHANNEL_GFX3);
    EXPECT_EQ(p3_ps1_music_channel_for_fidelity(2u), P3_PS1_MUSIC_CHANNEL_GFX2);
    EXPECT_EQ(p3_ps1_music_channel_for_fidelity(1u), P3_PS1_MUSIC_CHANNEL_GFX1);
    EXPECT_EQ(p3_ps1_music_channel_for_fidelity(0u), P3_PS1_MUSIC_CHANNEL_GFX1);

    EXPECT_EQ(p3_ps1_music_fidelity_for_shell_state(P3RS_PLAYING, 2u), 2u);
    EXPECT_EQ(p3_ps1_music_fidelity_for_shell_state(P3RS_PAUSED, 1u), 1u);
    EXPECT_EQ(p3_ps1_music_fidelity_for_shell_state(P3RS_RESULT, 0u), 0u);
    EXPECT_EQ(p3_ps1_music_fidelity_for_shell_state(P3RS_TITLE, 1u), P3_RUN_MAX_FIDELITY);
    EXPECT_EQ(p3_ps1_music_fidelity_for_shell_state(P3RS_MENU, 0u), P3_RUN_MAX_FIDELITY);
    EXPECT_EQ(p3_ps1_music_fidelity_for_shell_state(P3RS_OPTIONS, 2u), P3_RUN_MAX_FIDELITY);
    EXPECT_EQ(p3_ps1_music_fidelity_for_shell_state(P3RS_SCORES, 3u), P3_RUN_MAX_FIDELITY);
    EXPECT_EQ(p3_ps1_music_fidelity_for_shell_state(P3RS_CREDITS, 1u), P3_RUN_MAX_FIDELITY);
}

static void test_checked_startup_and_stable_frames(void)
{
    static const int startup_commands[] = {
        CdlNop,
        CdlSetmode,
        CdlDemute,
        CdlSetfilter,
        CdlGetparam,
        CdlSetloc,
        CdlReadS
    };
    P3Ps1Music music;

    fake_reset();
    p3_ps1_music_init(&music);

    EXPECT_EQ(music.initialized, 1u);
    EXPECT_EQ(music.applied_channel, P3_PS1_MUSIC_CHANNEL_GFX4);
    EXPECT_EQ(music.monitor_arm_delay, 40u);
    EXPECT_EQ(fake.configured_mode, TEST_MUSIC_MODE);
    EXPECT_EQ(fake.configured_file, P3_PS1_MUSIC_XA_FILE);
    EXPECT_EQ(fake.configured_channel, P3_PS1_MUSIC_CHANNEL_GFX4);
    EXPECT_EQ(fake.read_s_nonnull_parameters, 0);
    EXPECT_EQ(fake.wait_idle_calls, 0);
    expect_command_history(startup_commands, (int)(sizeof(startup_commands) / sizeof(startup_commands[0])));

    fake_clear_histories();
    update_many(&music, 4u, 160);
    EXPECT_EQ(fake.command_history_count, 0);
    EXPECT_EQ(fake.volume_history_count, 0);
}

static void test_same_update_transition_rapid_changes_and_result_policy(void)
{
    P3Ps1Music music;
    uint8_t fidelity;

    fake_reset();
    p3_ps1_music_init(&music);
    update_many(&music, 4u, 40);
    fake_clear_histories();

    fidelity = p3_ps1_music_fidelity_for_shell_state(P3RS_RESULT, 0u);
    p3_ps1_music_update_for_fidelity(&music, fidelity);
    EXPECT_EQ(music.requested_channel, P3_PS1_MUSIC_CHANNEL_GFX1);
    EXPECT_EQ(music.applied_channel, P3_PS1_MUSIC_CHANNEL_GFX1);
    EXPECT_EQ(fake.command_history_count, 1);
    EXPECT_EQ(fake.command_history[0], CdlSetfilter);
    EXPECT_EQ(fake.volume_history_count, 0);

    /* Leaving RESULT requests GFX4 and applies it in that same update. */
    fidelity = p3_ps1_music_fidelity_for_shell_state(P3RS_MENU, 0u);
    p3_ps1_music_update_for_fidelity(&music, fidelity);
    EXPECT_EQ(music.applied_channel, P3_PS1_MUSIC_CHANNEL_GFX4);
    EXPECT_EQ(fake.command_history_count, 2);
    EXPECT_EQ(fake.filter_history[0], P3_PS1_MUSIC_CHANNEL_GFX1);
    EXPECT_EQ(fake.filter_history[1], P3_PS1_MUSIC_CHANNEL_GFX4);
    EXPECT_EQ(fake.volume_history_count, 0);

    fake_clear_histories();
    p3_ps1_music_update_for_fidelity(&music, 3u);
    p3_ps1_music_update_for_fidelity(&music, 2u);
    EXPECT_EQ(music.applied_channel, P3_PS1_MUSIC_CHANNEL_GFX2);
    EXPECT_EQ(fake.command_history_count, 2);
    EXPECT_EQ(fake.filter_history[0], P3_PS1_MUSIC_CHANNEL_GFX3);
    EXPECT_EQ(fake.filter_history[1], P3_PS1_MUSIC_CHANNEL_GFX2);
    EXPECT_EQ(fake.volume_history_count, 0);
}

static void test_takeover_duck_and_release(void)
{
    P3Ps1Music music;
    int previous_volume;
    int i;

    fake_reset();
    p3_ps1_music_init(&music);
    fake_clear_histories();

    p3_ps1_music_set_takeover_duck(&music, 1u);
    EXPECT_EQ(music.duck_requested, 1u);
    EXPECT_EQ(music.volume_state, P3_PS1_MUSIC_VOLUME_DUCKED);
    EXPECT_EQ(music.output_volume, TEST_CD_VOLUME_DUCKED);
    EXPECT_EQ(fake.volume_history_count, 1);
    EXPECT_EQ(fake.volume_history[0], TEST_CD_VOLUME_DUCKED);
    EXPECT_EQ(fake.command_history_count, 0);

    /* Holding the takeover does not rewrite the SPU mixer every field. */
    p3_ps1_music_set_takeover_duck(&music, 1u);
    EXPECT_EQ(fake.volume_history_count, 1);

    previous_volume = TEST_CD_VOLUME_DUCKED;
    for (i = 0; i < TEST_DUCK_RELEASE_FRAMES; i++) {
        p3_ps1_music_set_takeover_duck(&music, 0u);
        EXPECT_TRUE((int)music.output_volume > previous_volume);
        EXPECT_TRUE(music.output_volume <= TEST_CD_VOLUME_NORMAL);
        previous_volume = music.output_volume;
    }
    EXPECT_EQ(music.duck_requested, 0u);
    EXPECT_EQ(music.duck_release_frames, 0u);
    EXPECT_EQ(music.volume_state, P3_PS1_MUSIC_VOLUME_NORMAL);
    EXPECT_EQ(music.output_volume, TEST_CD_VOLUME_NORMAL);
    EXPECT_EQ(fake.volume_history_count, 1 + TEST_DUCK_RELEASE_FRAMES);

    p3_ps1_music_set_takeover_duck(&music, 0u);
    EXPECT_EQ(fake.volume_history_count, 1 + TEST_DUCK_RELEASE_FRAMES);
}

static void test_streamed_filter_survives_result_pointer_theft(void)
{
    P3Ps1Music music;

    fake_reset();
    p3_ps1_music_init(&music);
    /* The monitor is still disarmed, so this adversarial DataReady steals the
     * result buffer but is correctly ignored as an old tail sentinel. */
    fake.data_ready_command = CdlSetfilter;
    fake.data_ready_count = 1;
    fake_clear_histories();

    p3_ps1_music_update_for_fidelity(&music, 3u);
    EXPECT_EQ(music.applied_channel, P3_PS1_MUSIC_CHANNEL_GFX3);
    EXPECT_EQ(music.last_error, P3_PS1_MUSIC_OK);
    EXPECT_EQ(fake.get_sector_calls, 1);
    EXPECT_EQ(fake.command_history_count, 1);
    EXPECT_EQ(fake.command_history[0], CdlSetfilter);
}

static void test_filter_int5_recovery(void)
{
    static const int expected_commands[] = {
        CdlSetfilter,
        CdlNop,
        CdlSetmode,
        CdlDemute,
        CdlSetfilter,
        CdlGetparam,
        CdlSetloc,
        CdlReadS
    };
    P3Ps1Music music;

    fake_reset();
    p3_ps1_music_init(&music);
    update_many(&music, 4u, 40);
    fake.status_error_command = CdlSetfilter;
    fake.status_error_count = 1;
    fake.wait_idle_result = 0;
    fake_clear_histories();

    /* The fake returns success and INT5/error status. Applied must not move. */
    p3_ps1_music_update_for_fidelity(&music, 2u);
    EXPECT_EQ(music.applied_channel, P3_PS1_MUSIC_CHANNEL_GFX4);
    EXPECT_EQ(music.volume_state, P3_PS1_MUSIC_VOLUME_NORMAL);
    EXPECT_EQ(music.last_error, P3_PS1_MUSIC_ERROR_CD_COMMAND);
    EXPECT_EQ(fake.stale_disk_error, 1);

    /* A rapid request change during recovery must be folded into the checked
     * recovery filter rather than issuing a competing live Setfilter. */
    update_many(&music, 1u, 5);
    EXPECT_EQ(fake.command_history_count, 1);
    p3_ps1_music_update_for_fidelity(&music, 1u);

    EXPECT_EQ(fake.wait_idle_calls, 0);
    EXPECT_EQ(fake.stale_disk_error, 0);
    EXPECT_EQ(music.applied_channel, P3_PS1_MUSIC_CHANNEL_GFX1);
    EXPECT_EQ(music.loop_restarts, 1u);
    EXPECT_EQ(fake.filter_history[0], P3_PS1_MUSIC_CHANNEL_GFX2);
    EXPECT_EQ(fake.filter_history[1], P3_PS1_MUSIC_CHANNEL_GFX1);
    expect_command_history(expected_commands, (int)(sizeof(expected_commands) / sizeof(expected_commands[0])));
    EXPECT_EQ(fake.volume_history_count, 0);
}

static void test_startup_int5_and_getparam_mismatch_recover(void)
{
    P3Ps1Music music;

    fake_reset();
    fake.status_error_command = CdlSetmode;
    fake.status_error_count = 1;
    fake.wait_idle_result = 0;
    p3_ps1_music_init(&music);
    EXPECT_EQ(music.initialized, 0u);
    EXPECT_EQ(music.applied_channel, P3_PS1_MUSIC_CHANNEL_INVALID);
    EXPECT_EQ(fake.stale_disk_error, 1);

    update_many(&music, 2u, 59);
    EXPECT_EQ(fake.control_calls[CdlNop], 1);
    p3_ps1_music_update_for_fidelity(&music, 2u);
    EXPECT_EQ(music.initialized, 1u);
    EXPECT_EQ(music.applied_channel, P3_PS1_MUSIC_CHANNEL_GFX2);
    EXPECT_EQ(fake.control_calls[CdlNop], 2);
    EXPECT_EQ(fake.wait_idle_calls, 0);

    fake_reset();
    fake.getparam_mismatch_count = 1;
    p3_ps1_music_init(&music);
    EXPECT_EQ(music.initialized, 0u);
    EXPECT_EQ(music.applied_channel, P3_PS1_MUSIC_CHANNEL_INVALID);
    update_many(&music, 3u, 60);
    EXPECT_EQ(music.initialized, 1u);
    EXPECT_EQ(music.applied_channel, P3_PS1_MUSIC_CHANNEL_GFX3);

    fake_reset();
    fake.data_ready_command = CdlGetparam;
    fake.data_ready_count = 1;
    p3_ps1_music_init(&music);
    EXPECT_EQ(music.initialized, 0u);
    EXPECT_EQ(music.applied_channel, P3_PS1_MUSIC_CHANNEL_INVALID);
    EXPECT_EQ(fake.get_sector_calls, 1);
    update_many(&music, 4u, 60);
    EXPECT_EQ(music.initialized, 1u);
    EXPECT_EQ(music.applied_channel, P3_PS1_MUSIC_CHANNEL_GFX4);

    /* INT4 consumes the same global result pointer through a separate SDK
     * callback. Checked startup commands must reject that stolen response. */
    fake_reset();
    fake.data_end_command = CdlGetparam;
    fake.data_end_count = 1;
    p3_ps1_music_init(&music);
    EXPECT_EQ(music.initialized, 0u);
    EXPECT_EQ(music.applied_channel, P3_PS1_MUSIC_CHANNEL_INVALID);
    update_many(&music, 4u, 60);
    EXPECT_EQ(music.initialized, 1u);
    EXPECT_EQ(music.applied_channel, P3_PS1_MUSIC_CHANNEL_GFX4);

    fake_reset();
    fake.return_failure_command = CdlSetmode;
    fake.return_failure_count = 1;
    p3_ps1_music_init(&music);
    EXPECT_EQ(music.initialized, 0u);
    update_many(&music, 4u, 60);
    EXPECT_EQ(music.initialized, 1u);
}

static void test_late_sentinel_rearm_and_async_disk_error(void)
{
    static const int normal_restart[] = { CdlSetloc, CdlReadS };
    static const int recovery_restart[] = {
        CdlNop,
        CdlSetmode,
        CdlDemute,
        CdlSetfilter,
        CdlGetparam,
        CdlSetloc,
        CdlReadS
    };
    P3Ps1Music music;

    fake_reset();
    p3_ps1_music_init(&music);
    EXPECT_TRUE(fake.ready_callback != 0);

    fake.ready_callback(CdlDataReady, 0);
    update_many(&music, 4u, 39);
    fake.ready_callback(CdlDataReady, 0);
    EXPECT_EQ(fake.get_sector_calls, 2);
    EXPECT_EQ(fake.get_sector_words, 512);
    EXPECT_EQ(music.restart_requests, 0u);

    /* The 40th update arms the sentinel monitor. */
    p3_ps1_music_update_for_fidelity(&music, 4u);
    fake.ready_callback(CdlDataReady, 0);
    fake_clear_histories();
    p3_ps1_music_update_for_fidelity(&music, 3u);
    EXPECT_EQ(music.restart_requests, 1u);
    EXPECT_EQ(music.loop_restarts, 1u);
    EXPECT_EQ(music.applied_channel, P3_PS1_MUSIC_CHANNEL_GFX4);
    EXPECT_EQ(music.volume_state, P3_PS1_MUSIC_VOLUME_NORMAL);
    expect_command_history(normal_restart, (int)(sizeof(normal_restart) / sizeof(normal_restart[0])));

    /* A late old-tail sentinel immediately after ReadS is drained and ignored. */
    fake.ready_callback(CdlDataReady, 0);
    fake_clear_histories();
    p3_ps1_music_update_for_fidelity(&music, 3u);
    EXPECT_EQ(fake.command_history_count, 1);
    EXPECT_EQ(fake.command_history[0], CdlSetfilter);
    EXPECT_EQ(music.applied_channel, P3_PS1_MUSIC_CHANNEL_GFX3);
    EXPECT_EQ(music.loop_restarts, 1u);
    p3_ps1_music_update_for_fidelity(&music, 3u);

    /* DiskError remains actionable while DataReady monitoring is disarmed. */
    fake.ready_callback(CdlDiskError, 0);
    fake_clear_histories();
    update_many(&music, 3u, 5);
    EXPECT_EQ(fake.command_history_count, 0);
    p3_ps1_music_update_for_fidelity(&music, 3u);
    EXPECT_EQ(music.restart_requests, 2u);
    EXPECT_EQ(music.loop_restarts, 2u);
    expect_command_history(recovery_restart, (int)(sizeof(recovery_restart) / sizeof(recovery_restart[0])));
}

static void test_reads_error_then_recover_with_explicit_commands(void)
{
    static const int expected_commands[] = {
        CdlSetloc,
        CdlReadS,
        CdlNop,
        CdlSetmode,
        CdlDemute,
        CdlSetfilter,
        CdlGetparam,
        CdlSetloc,
        CdlReadS
    };
    P3Ps1Music music;

    fake_reset();
    p3_ps1_music_init(&music);
    update_many(&music, 4u, 40);
    fake.ready_callback(CdlDataReady, 0);
    fake.status_error_command = CdlReadS;
    fake.status_error_count = 1;
    fake_clear_histories();

    p3_ps1_music_update_for_fidelity(&music, 4u);
    EXPECT_EQ(music.loop_restarts, 0u);
    EXPECT_EQ(fake.stale_disk_error, 1);
    update_many(&music, 4u, 5);
    EXPECT_EQ(fake.command_history_count, 2);
    p3_ps1_music_update_for_fidelity(&music, 4u);

    EXPECT_EQ(fake.stale_disk_error, 0);
    EXPECT_EQ(fake.read_s_nonnull_parameters, 0);
    EXPECT_EQ(music.loop_restarts, 1u);
    expect_command_history(expected_commands, (int)(sizeof(expected_commands) / sizeof(expected_commands[0])));
}

static void test_data_end_fallback_and_late_event_suppression(void)
{
    static const int restart_commands[] = { CdlSetloc, CdlReadS };
    P3Ps1Music music;

    fake_reset();
    p3_ps1_music_init(&music);
    EXPECT_TRUE(fake.autopause_callback != 0);

    /* INT4 from an old read is ignored while the new stream monitor is
     * deliberately disarmed. */
    fake.autopause_callback(CdlDataEnd, 0);
    update_many(&music, 4u, 39);
    fake.autopause_callback(CdlDataEnd, 0);
    EXPECT_EQ(music.restart_requests, 0u);
    EXPECT_EQ(music.loop_restarts, 0u);

    p3_ps1_music_update_for_fidelity(&music, 4u);
    fake.autopause_callback(CdlDataEnd, 0);
    fake_clear_histories();
    p3_ps1_music_update_for_fidelity(&music, 4u);
    EXPECT_EQ(music.restart_requests, 1u);
    EXPECT_EQ(music.loop_restarts, 1u);
    expect_command_history(restart_commands, (int)(sizeof(restart_commands) / sizeof(restart_commands[0])));

    /* A queued INT4 from the completed read cannot trigger a second restart. */
    fake.autopause_callback(CdlDataEnd, 0);
    fake_clear_histories();
    p3_ps1_music_update_for_fidelity(&music, 4u);
    EXPECT_EQ(music.loop_restarts, 1u);
    EXPECT_EQ(fake.command_history_count, 0);
}

int main(void)
{
    test_channel_and_shell_mapping();
    test_checked_startup_and_stable_frames();
    test_same_update_transition_rapid_changes_and_result_policy();
    test_takeover_duck_and_release();
    test_streamed_filter_survives_result_pointer_theft();
    test_filter_int5_recovery();
    test_startup_int5_and_getparam_mismatch_recover();
    test_late_sentinel_rearm_and_async_disk_error();
    test_reads_error_then_recover_with_explicit_commands();
    test_data_end_fallback_and_late_event_suppression();

    if (failures != 0) {
        fprintf(stderr, "%d PS1 music test(s) failed\n", failures);
        return 1;
    }

    printf("all PS1 music tests passed\n");
    return 0;
}
