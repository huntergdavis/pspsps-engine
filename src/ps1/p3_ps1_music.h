#ifndef P3_PS1_MUSIC_H
#define P3_PS1_MUSIC_H

#include <stdint.h>

#define P3_PS1_MUSIC_XA_FILE 1u
#define P3_PS1_MUSIC_CHANNEL_GFX4 0u
#define P3_PS1_MUSIC_CHANNEL_GFX3 1u
#define P3_PS1_MUSIC_CHANNEL_GFX2 2u
#define P3_PS1_MUSIC_CHANNEL_GFX1 3u

typedef enum P3Ps1MusicError {
    P3_PS1_MUSIC_OK = 0,
    P3_PS1_MUSIC_ERROR_CD_INIT,
    P3_PS1_MUSIC_ERROR_XA_NOT_FOUND,
    P3_PS1_MUSIC_ERROR_CD_BUSY,
    P3_PS1_MUSIC_ERROR_CD_COMMAND
} P3Ps1MusicError;

typedef struct P3Ps1Music {
    uint8_t initialized;
    uint8_t current_channel;
    uint8_t desired_channel;
    uint8_t last_error;
    uint32_t play_requests;
    uint32_t loop_restarts;
    uint32_t failed_commands;
    uint32_t filter_changes;
} P3Ps1Music;

void p3_ps1_music_init(P3Ps1Music *music);
void p3_ps1_music_update_for_fidelity(P3Ps1Music *music, uint8_t fidelity);
uint8_t p3_ps1_music_channel_for_fidelity(uint8_t fidelity);
const char *p3_ps1_music_channel_name(uint8_t channel);

#endif
