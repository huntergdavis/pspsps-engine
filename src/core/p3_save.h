#ifndef P3_SAVE_H
#define P3_SAVE_H

#include "p3_scores.h"

#include <stddef.h>
#include <stdint.h>

#define P3_SAVE_VERSION 1u
#define P3_SAVE_MAX_BYTES 256u

typedef enum P3SaveStatus {
    P3_SAVE_OK = 0,
    P3_SAVE_INVALID,
    P3_SAVE_TOO_SMALL
} P3SaveStatus;

typedef enum P3ControlScheme {
    P3_CONTROL_SCHEME_CROSS_JUMP = 0,
    P3_CONTROL_SCHEME_SQUARE_JUMP,
    P3_CONTROL_SCHEME_COUNT
} P3ControlScheme;

typedef struct P3Settings {
    uint8_t sound_muted;
    uint8_t default_tier;
    uint8_t difficulty;
    uint8_t control_scheme;
    uint8_t reduced_camera_motion;
} P3Settings;

typedef struct P3Progress {
    uint16_t last_level_slot;
    uint16_t highest_unlocked_level;
    uint32_t completed_level_mask;
} P3Progress;

typedef struct P3SaveData {
    P3Settings settings;
    P3Progress progress;
    P3ScoreTable scores;
} P3SaveData;

void p3_save_defaults(P3SaveData *save);
size_t p3_save_encode(const P3SaveData *save, uint8_t *out, size_t capacity);
P3SaveStatus p3_save_decode(P3SaveData *save, const uint8_t *data, size_t size);

#endif
