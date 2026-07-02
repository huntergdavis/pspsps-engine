#ifndef P3_GAME_H
#define P3_GAME_H

#include "p3_input.h"
#include "p3_render.h"

#include <stdint.h>

#define P3_SCREEN_W 320
#define P3_SCREEN_H 240
#define P3_HUD_H 16
#define P3_TILE_SIZE 16
#define P3_PLAYER_GROUND_Y 192
#define P3_PLAYER_MIN_X 0
#define P3_PLAYER_MAX_X 300
#define P3_PLAYER_RUN_SPEED 2
#define P3_PLAYER_JUMP_VELOCITY -10
#define P3_PLAYER_GRAVITY 1
#define P3_PLAYER_MAX_FALL_SPEED 12

typedef struct P3Game {
    uint32_t frame;
    uint32_t score;
    uint16_t treats;
    int16_t player_x;
    int16_t player_y;
    int16_t player_vx;
    int16_t player_vy;
    uint8_t player_on_ground;
} P3Game;

void p3_game_init(P3Game *game);
void p3_game_step(P3Game *game, const P3Input *input);
void p3_game_build_render_list(const P3Game *game, P3RenderList *out);
uint32_t p3_game_state_hash(const P3Game *game);

#endif
