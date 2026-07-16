#ifndef P3_PS1_MUSIC_H
#define P3_PS1_MUSIC_H

#include <stdint.h>

#define P3_PS1_MUSIC_XA_FILE 1u
#define P3_PS1_MUSIC_CHANNEL_GFX4 0u
#define P3_PS1_MUSIC_CHANNEL_GFX3 1u
#define P3_PS1_MUSIC_CHANNEL_GFX2 2u
#define P3_PS1_MUSIC_CHANNEL_GFX1 3u
#define P3_PS1_MUSIC_CHANNEL_INVALID 0xffu

typedef enum P3Ps1MusicError {
    P3_PS1_MUSIC_OK = 0,
    P3_PS1_MUSIC_ERROR_CD_INIT,
    P3_PS1_MUSIC_ERROR_XA_NOT_FOUND,
    P3_PS1_MUSIC_ERROR_CD_BUSY,
    P3_PS1_MUSIC_ERROR_CD_COMMAND
} P3Ps1MusicError;

typedef enum P3Ps1MusicVolume {
    P3_PS1_MUSIC_VOLUME_UNKNOWN = 0,
    P3_PS1_MUSIC_VOLUME_MUTED,
    P3_PS1_MUSIC_VOLUME_NORMAL,
    P3_PS1_MUSIC_VOLUME_DUCKED,
    P3_PS1_MUSIC_VOLUME_RELEASING
} P3Ps1MusicVolume;

typedef struct P3Ps1Music {
    uint8_t initialized;
    uint8_t applied_channel; /* last filter accepted by checked controller state */
    uint8_t requested_channel;
    uint8_t volume_state;
    uint8_t monitor_arm_delay;
    uint8_t startup_retry_delay;
    uint8_t restart_retry_delay;
    uint8_t last_error;
    uint8_t duck_requested;
    uint8_t duck_release_frames;
    uint16_t output_volume;
    uint32_t play_requests;
    uint32_t loop_restarts;
    uint32_t restart_requests;
    uint32_t failed_commands;
    uint32_t filter_changes;
} P3Ps1Music;

void p3_ps1_music_init(P3Ps1Music *music);
void p3_ps1_music_set_takeover_duck(P3Ps1Music *music, uint8_t ducked);
void p3_ps1_music_update_for_fidelity(P3Ps1Music *music, uint8_t fidelity);
uint8_t p3_ps1_music_channel_for_fidelity(uint8_t fidelity);
uint8_t p3_ps1_music_fidelity_for_shell_state(uint8_t shell_state, uint8_t runner_fidelity);
const char *p3_ps1_music_channel_name(uint8_t channel);

#endif
