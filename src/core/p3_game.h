#ifndef P3_GAME_H
#define P3_GAME_H

#include "p3_audio.h"
#include "p3_input.h"
#include "p3_level.h"
#include "p3_render.h"

#include <stdint.h>

#define P3_SCREEN_W 320
#define P3_SCREEN_H 240
#define P3_HUD_H 16
#define P3_TILE_SIZE 16
#define P3_PLAYER_GROUND_Y 192
#define P3_PLAYER_MIN_X 0
#define P3_PLAYER_MAX_X 300
#define P3_PLAYER_COLLISION_W 16
#define P3_PLAYER_COLLISION_H 16
#define P3_PLAYER_RUN_SPEED 2
#define P3_PLAYER_JUMP_VELOCITY -10
#define P3_PLAYER_TRAMPOLINE_VELOCITY -16
#define P3_PLAYER_GRAVITY 1
#define P3_PLAYER_MAX_FALL_SPEED 12
#define P3_PLAYER_GLIDE_FALL_SPEED 3
#define P3_STAR_BONE_FRAMES 480u
#define P3_LIFT_TRAVEL_PIXELS 32
#define P3_LIFT_PERIOD_FRAMES 120u
#define P3_HAZARD_PATROL_PIXELS 32
#define P3_HAZARD_PATROL_PERIOD_FRAMES 96u
#define P3_CHASER_ALERT_X_PIXELS 64
#define P3_CHASER_ALERT_Y_PIXELS 24
#define P3_CHASER_LUNGE_PIXELS 24
#define P3_SPRINGER_HOP_PIXELS 24
#define P3_SPRINGER_HOP_PERIOD_FRAMES 84u
#define P3_SWOOPER_WEAVE_X_PIXELS 32
#define P3_SWOOPER_WEAVE_Y_PIXELS 16
#define P3_SWOOPER_WEAVE_PERIOD_FRAMES 120u
#define P3_ENEMY_STOMP_SCORE 200u
#define P3_ENEMY_STOMP_BOUNCE_VELOCITY -8
#define P3_CAMERA_TARGET_X 120

#define P3_DIFFICULTY_EASY 0u
#define P3_DIFFICULTY_NORMAL 1u
#define P3_DIFFICULTY_HARD 2u

typedef enum P3FidelityTier {
    P3_FIDELITY_GLYPH = 0,
    P3_FIDELITY_MONO,
    P3_FIDELITY_INDEXED,
    P3_FIDELITY_COUNT
} P3FidelityTier;

typedef struct P3Game {
    uint32_t frame;
    uint32_t score;
    uint16_t treats;
    int16_t player_x;
    int16_t player_y;
    int16_t player_vx;
    int16_t player_vy;
    int16_t camera_x;
    int16_t camera_y;
    int16_t respawn_x;
    int16_t respawn_y;
    P3AudioList audio;
    uint64_t collected_entities_mask;
    uint64_t activated_entities_mask;
    uint64_t defeated_entities_mask;
    uint32_t completion_frame;
    uint32_t respawn_count;
    uint16_t star_frames;
    uint16_t active_checkpoint;
    uint8_t goal_reached;
    uint8_t flutter_unlocked;
    uint8_t player_on_ground;
    uint8_t reduced_camera_motion;
    uint8_t difficulty;
    P3FidelityTier fidelity_tier;
    const P3Level *level;
} P3Game;

void p3_game_init(P3Game *game);
void p3_game_step(P3Game *game, const P3Input *input);
void p3_game_set_fidelity_tier(P3Game *game, P3FidelityTier tier);
void p3_game_set_reduced_camera_motion(P3Game *game, uint8_t enabled);
void p3_game_set_difficulty(P3Game *game, uint8_t difficulty);
void p3_game_set_level(P3Game *game, const P3Level *level);
void p3_game_build_render_list(const P3Game *game, P3RenderList *out);
void p3_game_build_audio_list(const P3Game *game, P3AudioList *out);
uint32_t p3_game_state_hash(const P3Game *game);
const char *p3_game_fidelity_name(P3FidelityTier tier);

#endif
