#include "p3_game.h"

#include <stdio.h>
#include <string.h>

typedef struct P3SceneTile {
    int16_t x;
    int16_t y;
    const char *id;
} P3SceneTile;

typedef struct P3SceneSprite {
    int16_t x;
    int16_t y;
    const char *id;
} P3SceneSprite;

static const P3SceneTile TINY_SCENE_TILES[] = {
    {0, 224, "ground"},
    {16, 224, "ground"},
    {32, 224, "ground"},
    {48, 224, "ground"},
    {64, 224, "ground"},
    {80, 224, "ground"},
    {96, 224, "ground"},
    {112, 224, "ground"},
    {128, 224, "ground"},
    {144, 224, "ground"},
    {160, 224, "ground"},
    {176, 224, "ground"},
    {192, 224, "ground"},
    {208, 224, "ground"},
    {224, 224, "ground"},
    {240, 224, "ground"},
    {256, 224, "ground"},
    {272, 224, "ground"},
    {288, 224, "ground"},
    {304, 224, "ground"},
    {144, 176, "brick"},
    {160, 176, "brick"},
    {176, 176, "brick"},
    {272, 192, "crumble"},
    {288, 192, "crumble"},
};

static const P3SceneSprite TINY_SCENE_SPRITES[] = {
    {184, 208, "prickle"},
    {240, 208, "steak"},
    {264, 128, "swooper"},
};

static uint32_t hash_byte(uint32_t hash, uint8_t byte)
{
    hash ^= byte;
    hash *= 16777619u;
    return hash;
}

static uint32_t hash_u16(uint32_t hash, uint16_t value)
{
    hash = hash_byte(hash, (uint8_t)(value & 0xFFu));
    hash = hash_byte(hash, (uint8_t)((value >> 8u) & 0xFFu));
    return hash;
}

static uint32_t hash_u32(uint32_t hash, uint32_t value)
{
    hash = hash_u16(hash, (uint16_t)(value & 0xFFFFu));
    hash = hash_u16(hash, (uint16_t)((value >> 16u) & 0xFFFFu));
    return hash;
}

static uint32_t hash_u64(uint32_t hash, uint64_t value)
{
    hash = hash_u32(hash, (uint32_t)(value & 0xFFFFFFFFu));
    hash = hash_u32(hash, (uint32_t)((value >> 32u) & 0xFFFFFFFFu));
    return hash;
}

static int16_t level_world_width(const P3Game *game)
{
    if (game->level == 0 || game->level->loaded == 0u) {
        return P3_SCREEN_W;
    }
    return (int16_t)(game->level->width_tiles * P3_TILE_SIZE);
}

static uint8_t clamp_difficulty(uint8_t difficulty)
{
    if (difficulty > P3_DIFFICULTY_HARD) {
        return P3_DIFFICULTY_NORMAL;
    }
    return difficulty;
}

static int16_t player_max_x(const P3Game *game)
{
    int16_t world_w;

    if (game->level == 0 || game->level->loaded == 0u) {
        return P3_PLAYER_MAX_X;
    }

    world_w = level_world_width(game);
    if (world_w <= P3_TILE_SIZE) {
        return P3_PLAYER_MIN_X;
    }
    return (int16_t)(world_w - P3_TILE_SIZE);
}

static int game_has_loaded_level(const P3Game *game)
{
    return game->level != 0 && game->level->loaded != 0u;
}

static int16_t lift_surface_y_at(const P3LevelEntity *entity, uint32_t frame, uint16_t index);
static int player_has_loaded_floor(const P3Game *game, int16_t *out_top_y);
static void update_camera(P3Game *game);

static int entity_is_collected(const P3Game *game, uint16_t index)
{
    if (index >= 64u) {
        return 0;
    }
    return (game->collected_entities_mask & (UINT64_C(1) << index)) != 0u;
}

static void mark_entity_collected(P3Game *game, uint16_t index)
{
    if (index < 64u) {
        game->collected_entities_mask |= (UINT64_C(1) << index);
    }
}

static int entity_is_activated(const P3Game *game, uint16_t index)
{
    if (index >= 64u) {
        return 0;
    }
    return (game->activated_entities_mask & (UINT64_C(1) << index)) != 0u;
}

static void mark_entity_activated(P3Game *game, uint16_t index)
{
    if (index < 64u) {
        game->activated_entities_mask |= (UINT64_C(1) << index);
    }
}

static int entity_is_defeated(const P3Game *game, uint16_t index)
{
    if (index >= 64u) {
        return 0;
    }
    return (game->defeated_entities_mask & (UINT64_C(1) << index)) != 0u;
}

static void mark_entity_defeated(P3Game *game, uint16_t index)
{
    if (index < 64u) {
        game->defeated_entities_mask |= (UINT64_C(1) << index);
    }
}

static int16_t player_right_x(const P3Game *game)
{
    return (int16_t)(game->player_x + P3_PLAYER_COLLISION_W - 1);
}

static int16_t player_bottom_y(const P3Game *game)
{
    return (int16_t)(game->player_y + P3_PLAYER_COLLISION_H - 1);
}

static int span_overlaps_player_x(const P3LevelTileSpan *span, int16_t left_x, int16_t right_x)
{
    int16_t span_left = (int16_t)(span->x * P3_TILE_SIZE);
    int16_t span_right = (int16_t)((span->x + span->len) * P3_TILE_SIZE - 1);

    return right_x >= span_left && left_x <= span_right;
}

static int span_overlaps_y(const P3LevelTileSpan *span, int16_t top_y, int16_t bottom_y)
{
    int16_t span_top = (int16_t)(span->y * P3_TILE_SIZE);
    int16_t span_bottom = (int16_t)(span_top + P3_TILE_SIZE - 1);

    return bottom_y >= span_top && top_y <= span_bottom;
}

static int pickup_reward(const char *kind, uint32_t *out_score, uint16_t *out_treats)
{
    if (kind == 0 || out_score == 0 || out_treats == 0) {
        return 0;
    }
    if (strcmp(kind, "kibble") == 0) {
        *out_score = 100u;
        *out_treats = 1u;
        return 1;
    }
    if (strcmp(kind, "big_kibble") == 0) {
        *out_score = 500u;
        *out_treats = 5u;
        return 1;
    }
    if (strcmp(kind, "zoomies_treat") == 0) {
        *out_score = 1000u;
        *out_treats = 1u;
        return 1;
    }
    return 0;
}

static int entity_kind_is_collectible(const char *kind)
{
    uint32_t score = 0u;
    uint16_t treats = 0u;

    if (kind == 0) {
        return 0;
    }
    return pickup_reward(kind, &score, &treats) ||
           strcmp(kind, "star_bone") == 0 ||
           strcmp(kind, "flutter_collar") == 0;
}

static int entity_kind_is_hazard(const char *kind)
{
    if (kind == 0) {
        return 0;
    }
    return strcmp(kind, "prickle") == 0 ||
           strcmp(kind, "boneling") == 0 ||
           strcmp(kind, "chaser") == 0 ||
           strcmp(kind, "springer") == 0 ||
           strcmp(kind, "rollo") == 0 ||
           strcmp(kind, "swooper") == 0;
}

static int entity_kind_is_stompable_hazard(const char *kind)
{
    return entity_kind_is_hazard(kind) && strcmp(kind, "prickle") != 0;
}

static int entity_kind_uses_ground_patrol(const char *kind)
{
    if (kind == 0) {
        return 0;
    }
    return strcmp(kind, "boneling") == 0 ||
           strcmp(kind, "rollo") == 0;
}

static int16_t abs_i16(int16_t value)
{
    return value < 0 ? (int16_t)-value : value;
}

static int16_t triangle_offset_at(uint32_t frame, uint16_t index, uint32_t period, int16_t travel)
{
    uint32_t phase;
    uint32_t half_period;
    uint32_t travel_phase;

    if (period == 0u || travel <= 0) {
        return 0;
    }

    phase = (frame + (uint32_t)index * 11u) % period;
    half_period = period / 2u;
    if (half_period == 0u) {
        return 0;
    }
    travel_phase = phase <= half_period ? phase : period - phase;
    return (int16_t)((int32_t)travel_phase * travel / (int32_t)half_period);
}

static int16_t clamp_entity_x_to_level(const P3Game *game, int16_t x)
{
    int16_t max_x = (int16_t)(level_world_width(game) - P3_TILE_SIZE);

    if (x < 0) {
        return 0;
    }
    if (x > max_x) {
        return max_x;
    }
    return x;
}

static int ground_hazard_support_bounds(
    const P3Game *game,
    const P3LevelEntity *entity,
    int16_t *out_min_x,
    int16_t *out_max_x
)
{
    uint16_t support_y;

    if (!game_has_loaded_level(game) || entity == 0 || out_min_x == 0 || out_max_x == 0 ||
        entity->y == UINT16_MAX) {
        return 0;
    }

    support_y = (uint16_t)(entity->y + 1u);
    for (uint16_t i = 0u; i < game->level->tile_span_count; i++) {
        const P3LevelTileSpan *span = &game->level->tile_spans[i];

        if (span->y != support_y ||
            !p3_level_tile_is_solid(game->level, span->kind) ||
            entity->x < span->x ||
            entity->x >= (uint16_t)(span->x + span->len)) {
            continue;
        }

        *out_min_x = (int16_t)(span->x * P3_TILE_SIZE);
        *out_max_x = (int16_t)((span->x + span->len - 1u) * P3_TILE_SIZE);
        return 1;
    }

    return 0;
}

static int16_t clamp_ground_hazard_x_to_support(
    const P3Game *game,
    const P3LevelEntity *entity,
    int16_t x
)
{
    int16_t min_x;
    int16_t max_x;

    if (!ground_hazard_support_bounds(game, entity, &min_x, &max_x)) {
        return x;
    }
    if (x < min_x) {
        return min_x;
    }
    if (x > max_x) {
        return max_x;
    }
    return x;
}

static int16_t chaser_x_at(const P3Game *game, int16_t x, int16_t y)
{
    int16_t player_center_x = (int16_t)(game->player_x + P3_PLAYER_COLLISION_W / 2);
    int16_t player_center_y = (int16_t)(game->player_y + P3_PLAYER_COLLISION_H / 2);
    int16_t chaser_center_x = (int16_t)(x + P3_TILE_SIZE / 2);
    int16_t chaser_center_y = (int16_t)(y + P3_TILE_SIZE / 2);
    int16_t dx = (int16_t)(player_center_x - chaser_center_x);
    int16_t dy = (int16_t)(player_center_y - chaser_center_y);
    int16_t travel;

    if (abs_i16(dx) > P3_CHASER_ALERT_X_PIXELS ||
        abs_i16(dy) > P3_CHASER_ALERT_Y_PIXELS) {
        return x;
    }

    travel = abs_i16(dx);
    if (travel > P3_CHASER_LUNGE_PIXELS) {
        travel = P3_CHASER_LUNGE_PIXELS;
    }
    if (dx < 0) {
        return (int16_t)(x - travel);
    }
    if (dx > 0) {
        return (int16_t)(x + travel);
    }
    return x;
}

static void loaded_entity_position_at(
    const P3Game *game,
    const P3LevelEntity *entity,
    const char *kind,
    uint16_t index,
    uint32_t frame,
    int16_t *out_x,
    int16_t *out_y
)
{
    int16_t x = (int16_t)(entity->x * P3_TILE_SIZE);
    int16_t y = (int16_t)(entity->y * P3_TILE_SIZE);

    if (strcmp(kind, "lift") == 0) {
        y = lift_surface_y_at(entity, frame, index);
    } else if (strcmp(kind, "chaser") == 0) {
        x = chaser_x_at(game, x, y);
    } else if (entity_kind_uses_ground_patrol(kind)) {
        x = (int16_t)(x - triangle_offset_at(
                              frame,
                              index,
                              P3_HAZARD_PATROL_PERIOD_FRAMES,
                              P3_HAZARD_PATROL_PIXELS
                          ));
        x = clamp_ground_hazard_x_to_support(game, entity, x);
    } else if (strcmp(kind, "springer") == 0) {
        y = (int16_t)(y - triangle_offset_at(
                              frame,
                              index,
                              P3_SPRINGER_HOP_PERIOD_FRAMES,
                              P3_SPRINGER_HOP_PIXELS
                          ));
    } else if (strcmp(kind, "swooper") == 0) {
        x = (int16_t)(x - triangle_offset_at(
                              frame,
                              index,
                              P3_SWOOPER_WEAVE_PERIOD_FRAMES,
                              P3_SWOOPER_WEAVE_X_PIXELS
                          ));
        y = (int16_t)(y + triangle_offset_at(
                              frame,
                              index,
                              P3_SWOOPER_WEAVE_PERIOD_FRAMES,
                              P3_SWOOPER_WEAVE_Y_PIXELS
                          ));
    }

    *out_x = clamp_entity_x_to_level(game, x);
    *out_y = y;
}

static const char *entity_prop_value(const P3Level *level, uint16_t entity_index, const char *key)
{
    if (level == 0 || key == 0 || entity_index >= level->entity_count) {
        return 0;
    }

    for (uint16_t i = 0u; i < level->prop_count; i++) {
        const P3LevelProp *prop = &level->props[i];
        if (prop->entity != entity_index ||
            prop->key >= level->prop_key_count ||
            prop->value >= level->prop_value_count ||
            strcmp(level->prop_keys[prop->key], key) != 0) {
            continue;
        }
        return level->prop_values[prop->value];
    }

    return 0;
}

static int entity_overlaps_player(const P3Game *game, const P3LevelEntity *entity)
{
    int16_t entity_left = (int16_t)(entity->x * P3_TILE_SIZE);
    int16_t entity_top = (int16_t)(entity->y * P3_TILE_SIZE);
    int16_t entity_right = (int16_t)(entity_left + P3_TILE_SIZE - 1);
    int16_t entity_bottom = (int16_t)(entity_top + P3_TILE_SIZE - 1);

    return player_right_x(game) >= entity_left &&
           game->player_x <= entity_right &&
           player_bottom_y(game) >= entity_top &&
           game->player_y <= entity_bottom;
}

static int positioned_entity_overlaps_player(const P3Game *game, int16_t entity_left, int16_t entity_top)
{
    int16_t entity_right = (int16_t)(entity_left + P3_TILE_SIZE - 1);
    int16_t entity_bottom = (int16_t)(entity_top + P3_TILE_SIZE - 1);

    return player_right_x(game) >= entity_left &&
           game->player_x <= entity_right &&
           player_bottom_y(game) >= entity_top &&
           game->player_y <= entity_bottom;
}

static int goal_overlaps_player(const P3Game *game)
{
    int16_t goal_left;
    int16_t goal_top;
    int16_t goal_right;
    int16_t goal_bottom;

    if (!game_has_loaded_level(game)) {
        return 0;
    }

    goal_left = (int16_t)(game->level->goal_x * P3_TILE_SIZE);
    goal_top = (int16_t)(game->level->goal_y * P3_TILE_SIZE);
    goal_right = (int16_t)(goal_left + P3_TILE_SIZE - 1);
    goal_bottom = (int16_t)(goal_top + P3_TILE_SIZE - 1);

    return player_right_x(game) >= goal_left &&
           game->player_x <= goal_right &&
           player_bottom_y(game) >= goal_top &&
           game->player_y <= goal_bottom;
}

static int checkpoint_overlaps_player(const P3Game *game, const P3LevelCheckpoint *checkpoint)
{
    int16_t checkpoint_left = (int16_t)(checkpoint->x * P3_TILE_SIZE);
    int16_t checkpoint_top = (int16_t)(checkpoint->y * P3_TILE_SIZE);
    int16_t checkpoint_right = (int16_t)(checkpoint_left + P3_TILE_SIZE - 1);
    int16_t checkpoint_bottom = (int16_t)(checkpoint_top + P3_TILE_SIZE - 1);

    return player_right_x(game) >= checkpoint_left &&
           game->player_x <= checkpoint_right &&
           player_bottom_y(game) >= checkpoint_top &&
           game->player_y <= checkpoint_bottom;
}

static void play_sfx(P3Game *game, const char *id)
{
    (void)p3_audio_push_sfx(&game->audio, id, P3_AUDIO_VOLUME_MAX, 0);
}

static void add_pickup_reward(P3Game *game, uint32_t score, uint16_t treats)
{
    if (UINT32_MAX - game->score < score) {
        game->score = UINT32_MAX;
    } else {
        game->score += score;
    }

    if (UINT16_MAX - game->treats < treats) {
        game->treats = UINT16_MAX;
    } else {
        game->treats = (uint16_t)(game->treats + treats);
    }
}

static int apply_collectible_effect(P3Game *game, const char *kind)
{
    uint32_t score = 0u;
    uint16_t treats = 0u;

    if (kind == 0) {
        return 0;
    }
    if (pickup_reward(kind, &score, &treats)) {
        add_pickup_reward(game, score, treats);
        play_sfx(game, P3_AUDIO_SFX_PICKUP);
        return 1;
    }
    if (strcmp(kind, "star_bone") == 0) {
        game->star_frames = P3_STAR_BONE_FRAMES;
        play_sfx(game, P3_AUDIO_SFX_PICKUP);
        return 1;
    }
    if (strcmp(kind, "flutter_collar") == 0) {
        game->flutter_unlocked = 1u;
        play_sfx(game, P3_AUDIO_SFX_PICKUP);
        return 1;
    }
    return 0;
}

static void collect_loaded_items(P3Game *game)
{
    if (!game_has_loaded_level(game)) {
        return;
    }

    for (uint16_t i = 0u; i < game->level->entity_count; i++) {
        const P3LevelEntity *entity = &game->level->entities[i];
        const char *kind = p3_level_entity_kind(game->level, entity->kind);

        if (entity_is_collected(game, i) || !entity_overlaps_player(game, entity)) {
            continue;
        }

        if (apply_collectible_effect(game, kind)) {
            mark_entity_collected(game, i);
        }
    }
}

static void set_loaded_respawn(P3Game *game, uint16_t x_tiles, uint16_t y_tiles)
{
    game->respawn_x = (int16_t)(x_tiles * P3_TILE_SIZE);
    game->respawn_y = (int16_t)(y_tiles * P3_TILE_SIZE);
}

static void update_loaded_checkpoint(P3Game *game)
{
    if (!game_has_loaded_level(game)) {
        return;
    }

    for (uint16_t i = 0u; i < game->level->checkpoint_count; i++) {
        const P3LevelCheckpoint *checkpoint = &game->level->checkpoints[i];
        if (game->active_checkpoint == i || !checkpoint_overlaps_player(game, checkpoint)) {
            continue;
        }
        game->active_checkpoint = i;
        set_loaded_respawn(game, checkpoint->x, checkpoint->y);
        return;
    }
}

static void snap_player_to_loaded_floor(P3Game *game)
{
    int16_t floor_top_y;

    if (player_has_loaded_floor(game, &floor_top_y)) {
        game->player_y = floor_top_y;
        game->player_on_ground = 1u;
    } else {
        game->player_on_ground = 0u;
    }
}

static uint32_t respawn_score_penalty(const P3Game *game)
{
    switch (game->difficulty) {
    case P3_DIFFICULTY_HARD: return 250u;
    case P3_DIFFICULTY_NORMAL: return 100u;
    default: return 0u;
    }
}

static void apply_respawn_score_penalty(P3Game *game)
{
    uint32_t penalty = respawn_score_penalty(game);

    if (game->score < penalty) {
        game->score = 0u;
        return;
    }
    game->score -= penalty;
}

static void respawn_loaded_player(P3Game *game)
{
    if (!game_has_loaded_level(game)) {
        return;
    }

    apply_respawn_score_penalty(game);
    game->player_x = game->respawn_x;
    game->player_y = game->respawn_y;
    game->player_vx = 0;
    game->player_vy = 0;
    game->respawn_count++;
    play_sfx(game, P3_AUDIO_SFX_RESPAWN);
    snap_player_to_loaded_floor(game);
    update_camera(game);
}

static int respawn_if_loaded_hazard_overlap(P3Game *game, int16_t previous_player_y)
{
    int16_t previous_foot_y;
    int16_t current_foot_y;

    if (!game_has_loaded_level(game)) {
        return 0;
    }
    if (game->star_frames > 0u) {
        return 0;
    }

    previous_foot_y = (int16_t)(previous_player_y + P3_PLAYER_COLLISION_H);
    current_foot_y = (int16_t)(game->player_y + P3_PLAYER_COLLISION_H);

    for (uint16_t i = 0u; i < game->level->entity_count; i++) {
        const P3LevelEntity *entity = &game->level->entities[i];
        const char *kind = p3_level_entity_kind(game->level, entity->kind);
        int16_t entity_x;
        int16_t entity_y;

        if (!entity_kind_is_hazard(kind) ||
            entity_is_defeated(game, i)) {
            continue;
        }

        loaded_entity_position_at(game, entity, kind, i, game->frame + 1u, &entity_x, &entity_y);
        if (!positioned_entity_overlaps_player(game, entity_x, entity_y)) {
            continue;
        }

        if (entity_kind_is_stompable_hazard(kind) &&
            current_foot_y > previous_foot_y &&
            previous_foot_y <= entity_y &&
            current_foot_y >= entity_y) {
            mark_entity_defeated(game, i);
            add_pickup_reward(game, P3_ENEMY_STOMP_SCORE, 0u);
            play_sfx(game, P3_AUDIO_SFX_STOMP);
            game->player_y = (int16_t)(entity_y - P3_PLAYER_COLLISION_H);
            game->player_vy = P3_ENEMY_STOMP_BOUNCE_VELOCITY;
            game->player_on_ground = 0u;
            return 0;
        }

        respawn_loaded_player(game);
        return 1;
    }

    return 0;
}

static void respawn_if_below_loaded_level(P3Game *game)
{
    int16_t level_bottom_y;

    if (!game_has_loaded_level(game)) {
        return;
    }

    level_bottom_y = (int16_t)(game->level->height_tiles * P3_TILE_SIZE);
    if (game->player_y > level_bottom_y) {
        respawn_loaded_player(game);
    }
}

static void update_loaded_goal(P3Game *game)
{
    if (!game_has_loaded_level(game) || game->goal_reached != 0u || !goal_overlaps_player(game)) {
        return;
    }
    game->goal_reached = 1u;
    game->completion_frame = game->frame;
    play_sfx(game, P3_AUDIO_SFX_GOAL);
}

static int find_loaded_right_wall_x(
    const P3Game *game,
    int16_t previous_x,
    int16_t current_x,
    int16_t *out_wall_x
)
{
    int16_t top_y = game->player_y;
    int16_t bottom_y = player_bottom_y(game);
    int16_t current_right_x = (int16_t)(current_x + P3_PLAYER_COLLISION_W - 1);
    int16_t best_wall_x = 32767;
    int found = 0;

    if (!game_has_loaded_level(game) || out_wall_x == 0 || current_x <= previous_x) {
        return 0;
    }

    for (uint16_t i = 0u; i < game->level->tile_span_count; i++) {
        const P3LevelTileSpan *span = &game->level->tile_spans[i];
        int16_t wall_left_x;
        int16_t wall_right_x;

        if (!p3_level_tile_is_solid(game->level, span->kind) ||
            !span_overlaps_y(span, top_y, bottom_y)) {
            continue;
        }

        wall_left_x = (int16_t)(span->x * P3_TILE_SIZE);
        wall_right_x = (int16_t)((span->x + span->len) * P3_TILE_SIZE - 1);
        if (current_right_x >= wall_left_x && current_x <= wall_right_x &&
            previous_x <= wall_left_x && wall_left_x < best_wall_x) {
            best_wall_x = wall_left_x;
            found = 1;
        }
    }

    if (!found) {
        return 0;
    }

    *out_wall_x = best_wall_x;
    return 1;
}

static int find_loaded_left_wall_x(
    const P3Game *game,
    int16_t previous_x,
    int16_t current_x,
    int16_t *out_wall_x
)
{
    int16_t top_y = game->player_y;
    int16_t bottom_y = player_bottom_y(game);
    int16_t previous_right_x = (int16_t)(previous_x + P3_PLAYER_COLLISION_W - 1);
    int16_t current_right_x = (int16_t)(current_x + P3_PLAYER_COLLISION_W - 1);
    int16_t best_wall_x = -32768;
    int found = 0;

    if (!game_has_loaded_level(game) || out_wall_x == 0 || current_x >= previous_x) {
        return 0;
    }

    for (uint16_t i = 0u; i < game->level->tile_span_count; i++) {
        const P3LevelTileSpan *span = &game->level->tile_spans[i];
        int16_t wall_left_x;
        int16_t wall_right_x;

        if (!p3_level_tile_is_solid(game->level, span->kind) ||
            !span_overlaps_y(span, top_y, bottom_y)) {
            continue;
        }

        wall_left_x = (int16_t)(span->x * P3_TILE_SIZE);
        wall_right_x = (int16_t)((span->x + span->len) * P3_TILE_SIZE - 1);
        if (current_x <= wall_right_x && current_right_x >= wall_left_x &&
            previous_right_x >= wall_right_x && wall_right_x > best_wall_x) {
            best_wall_x = wall_right_x;
            found = 1;
        }
    }

    if (!found) {
        return 0;
    }

    *out_wall_x = best_wall_x;
    return 1;
}

static void move_player_x(P3Game *game)
{
    int16_t previous_x = game->player_x;
    int16_t target_x = (int16_t)(game->player_x + game->player_vx);
    int16_t wall_x;

    if (game_has_loaded_level(game)) {
        if (target_x > previous_x && find_loaded_right_wall_x(game, previous_x, target_x, &wall_x)) {
            target_x = (int16_t)(wall_x - P3_PLAYER_COLLISION_W);
            game->player_vx = 0;
        } else if (target_x < previous_x && find_loaded_left_wall_x(game, previous_x, target_x, &wall_x)) {
            target_x = (int16_t)(wall_x + 1);
            game->player_vx = 0;
        }
    }

    game->player_x = target_x;
}

static int find_loaded_floor_top_y(
    const P3Game *game,
    int16_t min_foot_y,
    int16_t max_foot_y,
    int16_t *out_top_y
)
{
    int16_t best_floor_y = 32767;
    int found = 0;

    if (!game_has_loaded_level(game) || out_top_y == 0) {
        return 0;
    }

    for (uint16_t i = 0u; i < game->level->tile_span_count; i++) {
        const P3LevelTileSpan *span = &game->level->tile_spans[i];
        int16_t floor_y;

        if (!p3_level_tile_is_solid(game->level, span->kind) ||
            !span_overlaps_player_x(span, game->player_x, player_right_x(game))) {
            continue;
        }

        floor_y = (int16_t)(span->y * P3_TILE_SIZE);
        if (floor_y >= min_foot_y && floor_y <= max_foot_y && floor_y < best_floor_y) {
            best_floor_y = floor_y;
            found = 1;
        }
    }

    if (!found) {
        return 0;
    }

    *out_top_y = (int16_t)(best_floor_y - P3_PLAYER_COLLISION_H);
    return 1;
}

static int find_loaded_trampoline_top_y(
    const P3Game *game,
    int16_t min_foot_y,
    int16_t max_foot_y,
    int16_t *out_top_y
)
{
    int16_t best_top_y = 32767;
    int found = 0;

    if (!game_has_loaded_level(game) || out_top_y == 0 || max_foot_y <= min_foot_y) {
        return 0;
    }

    for (uint16_t i = 0u; i < game->level->entity_count; i++) {
        const P3LevelEntity *entity = &game->level->entities[i];
        const char *kind = p3_level_entity_kind(game->level, entity->kind);
        int16_t entity_left;
        int16_t entity_top;
        int16_t entity_right;

        if (strcmp(kind, "trampoline") != 0) {
            continue;
        }

        entity_left = (int16_t)(entity->x * P3_TILE_SIZE);
        entity_top = (int16_t)(entity->y * P3_TILE_SIZE);
        entity_right = (int16_t)(entity_left + P3_TILE_SIZE - 1);

        if (player_right_x(game) < entity_left ||
            game->player_x > entity_right ||
            entity_top < min_foot_y ||
            entity_top > max_foot_y ||
            entity_top >= best_top_y) {
            continue;
        }

        best_top_y = entity_top;
        found = 1;
    }

    if (!found) {
        return 0;
    }

    *out_top_y = (int16_t)(best_top_y - P3_PLAYER_COLLISION_H);
    return 1;
}

static int16_t lift_offset_y_at(uint32_t frame, uint16_t index)
{
    uint32_t phase = (frame + (uint32_t)index * 17u) % P3_LIFT_PERIOD_FRAMES;
    uint32_t half_period = P3_LIFT_PERIOD_FRAMES / 2u;
    uint32_t travel_phase = phase <= half_period ? phase : P3_LIFT_PERIOD_FRAMES - phase;

    return (int16_t)(-((int32_t)travel_phase * P3_LIFT_TRAVEL_PIXELS / (int32_t)half_period));
}

static int16_t lift_surface_y_at(const P3LevelEntity *entity, uint32_t frame, uint16_t index)
{
    return (int16_t)(entity->y * P3_TILE_SIZE + lift_offset_y_at(frame, index));
}

static int find_loaded_lift_surface_y_at(
    const P3Game *game,
    uint32_t frame,
    int16_t min_foot_y,
    int16_t max_foot_y,
    int16_t *out_surface_y,
    uint16_t *out_index
)
{
    int16_t best_surface_y = 32767;
    uint16_t best_index = UINT16_MAX;

    if (!game_has_loaded_level(game) || out_surface_y == 0 || max_foot_y < min_foot_y) {
        return 0;
    }

    for (uint16_t i = 0u; i < game->level->entity_count; i++) {
        const P3LevelEntity *entity = &game->level->entities[i];
        const char *kind = p3_level_entity_kind(game->level, entity->kind);
        int16_t entity_left;
        int16_t entity_right;
        int16_t surface_y;

        if (strcmp(kind, "lift") != 0) {
            continue;
        }

        entity_left = (int16_t)(entity->x * P3_TILE_SIZE);
        entity_right = (int16_t)(entity_left + P3_TILE_SIZE - 1);
        surface_y = lift_surface_y_at(entity, frame, i);

        if (player_right_x(game) < entity_left ||
            game->player_x > entity_right ||
            surface_y < min_foot_y ||
            surface_y > max_foot_y ||
            surface_y > best_surface_y ||
            (surface_y == best_surface_y && i >= best_index)) {
            continue;
        }

        best_surface_y = surface_y;
        best_index = i;
    }

    if (best_index == UINT16_MAX) {
        return 0;
    }

    *out_surface_y = best_surface_y;
    if (out_index != 0) {
        *out_index = best_index;
    }
    return 1;
}

static int ride_loaded_lift(P3Game *game)
{
    int16_t foot_y;
    int16_t surface_y;
    uint16_t index;

    if (!game_has_loaded_level(game)) {
        return 0;
    }

    foot_y = (int16_t)(game->player_y + P3_PLAYER_COLLISION_H);
    if (!find_loaded_lift_surface_y_at(game, game->frame, foot_y, foot_y, &surface_y, &index)) {
        return 0;
    }

    surface_y = lift_surface_y_at(&game->level->entities[index], game->frame + 1u, index);
    game->player_y = (int16_t)(surface_y - P3_PLAYER_COLLISION_H);
    game->player_vy = 0;
    game->player_on_ground = 1u;
    return 1;
}

static int player_has_loaded_floor(const P3Game *game, int16_t *out_top_y)
{
    int16_t foot_y = (int16_t)(game->player_y + P3_PLAYER_COLLISION_H);

    return find_loaded_floor_top_y(game, foot_y, foot_y, out_top_y);
}

static int find_loaded_ceiling_bottom_y(
    const P3Game *game,
    int16_t min_head_y,
    int16_t max_head_y,
    int16_t *out_bottom_y
)
{
    int16_t best_ceiling_y = -32768;
    int found = 0;

    if (!game_has_loaded_level(game) || out_bottom_y == 0) {
        return 0;
    }

    for (uint16_t i = 0u; i < game->level->tile_span_count; i++) {
        const P3LevelTileSpan *span = &game->level->tile_spans[i];
        int16_t ceiling_y;

        if (!p3_level_tile_is_solid(game->level, span->kind) ||
            !span_overlaps_player_x(span, game->player_x, player_right_x(game))) {
            continue;
        }

        ceiling_y = (int16_t)((span->y + 1u) * P3_TILE_SIZE - 1);
        if (ceiling_y >= min_head_y && ceiling_y < max_head_y && ceiling_y > best_ceiling_y) {
            best_ceiling_y = ceiling_y;
            found = 1;
        }
    }

    if (!found) {
        return 0;
    }

    *out_bottom_y = best_ceiling_y;
    return 1;
}

static int question_crossed_player_head(
    const P3Game *game,
    const P3LevelEntity *entity,
    int16_t current_y,
    int16_t previous_y,
    int16_t *out_bottom_y
)
{
    int16_t entity_left = (int16_t)(entity->x * P3_TILE_SIZE);
    int16_t entity_top = (int16_t)(entity->y * P3_TILE_SIZE);
    int16_t entity_right = (int16_t)(entity_left + P3_TILE_SIZE - 1);
    int16_t entity_bottom = (int16_t)(entity_top + P3_TILE_SIZE - 1);

    if (out_bottom_y == 0 ||
        player_right_x(game) < entity_left ||
        game->player_x > entity_right ||
        previous_y <= entity_bottom ||
        current_y > entity_bottom) {
        return 0;
    }

    *out_bottom_y = entity_bottom;
    return 1;
}

static int hit_loaded_question_block(P3Game *game, int16_t previous_y)
{
    int16_t best_bottom_y = -32768;
    uint16_t best_index = UINT16_MAX;

    if (!game_has_loaded_level(game)) {
        return 0;
    }

    for (uint16_t i = 0u; i < game->level->entity_count; i++) {
        const P3LevelEntity *entity = &game->level->entities[i];
        const char *kind = p3_level_entity_kind(game->level, entity->kind);
        int16_t bottom_y;

        if (strcmp(kind, "question") != 0 ||
            !question_crossed_player_head(game, entity, game->player_y, previous_y, &bottom_y)) {
            continue;
        }

        if (bottom_y > best_bottom_y) {
            best_bottom_y = bottom_y;
            best_index = i;
        }
    }

    if (best_index == UINT16_MAX) {
        return 0;
    }

    if (!entity_is_activated(game, best_index)) {
        const char *contents = entity_prop_value(game->level, best_index, "contains");

        if (apply_collectible_effect(game, contents)) {
            mark_entity_activated(game, best_index);
        }
    }

    game->player_y = (int16_t)(best_bottom_y + 1);
    game->player_vy = 0;
    return 1;
}

static void update_camera(P3Game *game)
{
    int16_t world_w = level_world_width(game);
    int16_t max_camera_x = 0;
    int16_t target_x;

    if (game->level == 0 || game->level->loaded == 0u || game->reduced_camera_motion != 0u || world_w <= P3_SCREEN_W) {
        game->camera_x = 0;
        game->camera_y = 0;
        return;
    }

    max_camera_x = (int16_t)(world_w - P3_SCREEN_W);
    target_x = (int16_t)(game->player_x - P3_CAMERA_TARGET_X);
    if (target_x < 0) {
        target_x = 0;
    } else if (target_x > max_camera_x) {
        target_x = max_camera_x;
    }

    game->camera_x = target_x;
    game->camera_y = 0;
}

void p3_game_init(P3Game *game)
{
    memset(game, 0, sizeof(*game));
    p3_audio_list_init(&game->audio);
    game->player_x = 32;
    game->player_y = P3_PLAYER_GROUND_Y;
    game->player_on_ground = 1u;
    game->fidelity_tier = P3_FIDELITY_INDEXED;
    game->difficulty = P3_DIFFICULTY_EASY;
    update_camera(game);
}

void p3_game_set_level(P3Game *game, const P3Level *level)
{
    if (game == 0) {
        return;
    }
    if (level == 0 || level->loaded == 0u) {
        p3_audio_list_init(&game->audio);
        game->level = 0;
        game->collected_entities_mask = 0u;
        game->activated_entities_mask = 0u;
        game->defeated_entities_mask = 0u;
        game->goal_reached = 0u;
        game->completion_frame = 0u;
        game->respawn_count = 0u;
        game->star_frames = 0u;
        game->flutter_unlocked = 0u;
        game->active_checkpoint = UINT16_MAX;
        game->respawn_x = game->player_x;
        game->respawn_y = game->player_y;
        update_camera(game);
        return;
    }

    game->level = level;
    p3_audio_list_init(&game->audio);
    game->collected_entities_mask = 0u;
    game->activated_entities_mask = 0u;
    game->defeated_entities_mask = 0u;
    game->goal_reached = 0u;
    game->completion_frame = 0u;
    game->respawn_count = 0u;
    game->star_frames = 0u;
    game->flutter_unlocked = 0u;
    game->active_checkpoint = UINT16_MAX;
    set_loaded_respawn(game, level->spawn_x, level->spawn_y);
    game->player_x = (int16_t)(level->spawn_x * P3_TILE_SIZE);
    game->player_y = (int16_t)(level->spawn_y * P3_TILE_SIZE);
    game->player_vx = 0;
    game->player_vy = 0;
    game->player_on_ground = player_has_loaded_floor(game, &game->player_y) ? 1u : 0u;
    update_camera(game);
}

void p3_game_step(P3Game *game, const P3Input *input)
{
    int16_t previous_player_y = game->player_y;

    p3_audio_list_init(&game->audio);

    if (game_has_loaded_level(game) && game->star_frames > 0u) {
        game->star_frames--;
    }

    if ((input->held & P3_BUTTON_LEFT) != 0u && (input->held & P3_BUTTON_RIGHT) == 0u) {
        game->player_vx = -P3_PLAYER_RUN_SPEED;
    } else if ((input->held & P3_BUTTON_RIGHT) != 0u && (input->held & P3_BUTTON_LEFT) == 0u) {
        game->player_vx = P3_PLAYER_RUN_SPEED;
    } else {
        game->player_vx = 0;
    }

    if ((input->pressed & P3_BUTTON_CROSS) != 0u && game->player_on_ground != 0u) {
        game->player_vy = P3_PLAYER_JUMP_VELOCITY;
        game->player_on_ground = 0u;
        play_sfx(game, P3_AUDIO_SFX_JUMP);
    }

    move_player_x(game);
    if (game->player_x < P3_PLAYER_MIN_X) {
        game->player_x = P3_PLAYER_MIN_X;
    } else if (game->player_x > player_max_x(game)) {
        game->player_x = player_max_x(game);
    }

    if (game_has_loaded_level(game) && game->player_on_ground != 0u) {
        int16_t floor_top_y;
        if (!ride_loaded_lift(game)) {
            if (player_has_loaded_floor(game, &floor_top_y)) {
                game->player_y = floor_top_y;
            } else {
                game->player_on_ground = 0u;
                game->player_vy = 0;
            }
        }
    }

    if (game->player_on_ground == 0u) {
        int16_t previous_y = game->player_y;
        if (game_has_loaded_level(game) &&
            game->flutter_unlocked != 0u &&
            (input->held & P3_BUTTON_CROSS) != 0u &&
            game->player_vy > P3_PLAYER_GLIDE_FALL_SPEED) {
            game->player_vy = P3_PLAYER_GLIDE_FALL_SPEED;
        }
        game->player_y = (int16_t)(game->player_y + game->player_vy);
        game->player_vy = (int16_t)(game->player_vy + P3_PLAYER_GRAVITY);
        if (game->player_vy > P3_PLAYER_MAX_FALL_SPEED) {
            game->player_vy = P3_PLAYER_MAX_FALL_SPEED;
        }
        if (game_has_loaded_level(game) &&
            game->flutter_unlocked != 0u &&
            (input->held & P3_BUTTON_CROSS) != 0u &&
            game->player_vy > P3_PLAYER_GLIDE_FALL_SPEED) {
            game->player_vy = P3_PLAYER_GLIDE_FALL_SPEED;
        }
        if (game_has_loaded_level(game) && game->player_y >= previous_y) {
            int16_t trampoline_top_y;
            int16_t lift_surface_y;
            int16_t floor_top_y;
            int16_t previous_foot_y = (int16_t)(previous_y + P3_PLAYER_COLLISION_H);
            int16_t current_foot_y = (int16_t)(game->player_y + P3_PLAYER_COLLISION_H);
            if (find_loaded_trampoline_top_y(game, previous_foot_y, current_foot_y, &trampoline_top_y)) {
                game->player_y = trampoline_top_y;
                game->player_vy = P3_PLAYER_TRAMPOLINE_VELOCITY;
                game->player_on_ground = 0u;
            } else if (find_loaded_lift_surface_y_at(
                           game,
                           game->frame + 1u,
                           previous_foot_y,
                           current_foot_y,
                           &lift_surface_y,
                           0
                       )) {
                game->player_y = (int16_t)(lift_surface_y - P3_PLAYER_COLLISION_H);
                game->player_vy = 0;
                game->player_on_ground = 1u;
            } else if (find_loaded_floor_top_y(game, previous_foot_y, current_foot_y, &floor_top_y)) {
                game->player_y = floor_top_y;
                game->player_vy = 0;
                game->player_on_ground = 1u;
            }
        } else if (game_has_loaded_level(game) && game->player_y < previous_y) {
            int16_t ceiling_bottom_y;
            if (!hit_loaded_question_block(game, previous_y) &&
                find_loaded_ceiling_bottom_y(game, game->player_y, previous_y, &ceiling_bottom_y)) {
                game->player_y = (int16_t)(ceiling_bottom_y + 1);
                game->player_vy = 0;
            }
        } else if (!game_has_loaded_level(game) && game->player_y >= P3_PLAYER_GROUND_Y) {
            game->player_y = P3_PLAYER_GROUND_Y;
            game->player_vy = 0;
            game->player_on_ground = 1u;
        }
    }

    update_camera(game);
    update_loaded_checkpoint(game);
    collect_loaded_items(game);
    if (!respawn_if_loaded_hazard_overlap(game, previous_player_y)) {
        update_loaded_goal(game);
    }
    respawn_if_below_loaded_level(game);
    game->frame++;
}

void p3_game_set_fidelity_tier(P3Game *game, P3FidelityTier tier)
{
    if (tier >= P3_FIDELITY_COUNT) {
        tier = P3_FIDELITY_INDEXED;
    }
    game->fidelity_tier = tier;
}

void p3_game_set_reduced_camera_motion(P3Game *game, uint8_t enabled)
{
    game->reduced_camera_motion = enabled == 0u ? 0u : 1u;
    update_camera(game);
}

void p3_game_set_difficulty(P3Game *game, uint8_t difficulty)
{
    game->difficulty = clamp_difficulty(difficulty);
}

static void push_tiny_scene(P3RenderList *out, uint16_t tier_flags)
{
    for (uint32_t i = 0u; i < (uint32_t)(sizeof(TINY_SCENE_TILES) / sizeof(TINY_SCENE_TILES[0])); i++) {
        if (!p3_render_push_tile(out, TINY_SCENE_TILES[i].x, TINY_SCENE_TILES[i].y, TINY_SCENE_TILES[i].id, tier_flags)) {
            return;
        }
    }

    for (uint32_t i = 0u; i < (uint32_t)(sizeof(TINY_SCENE_SPRITES) / sizeof(TINY_SCENE_SPRITES[0])); i++) {
        if (!p3_render_push_sprite(out, TINY_SCENE_SPRITES[i].x, TINY_SCENE_SPRITES[i].y, TINY_SCENE_SPRITES[i].id, tier_flags)) {
            return;
        }
    }
}

static void push_loaded_level(const P3Game *game, P3RenderList *out, uint16_t tier_flags)
{
    const P3Level *level = game->level;
    int16_t camera_x = game->camera_x;

    for (uint16_t i = 0u; i < level->tile_span_count; i++) {
        const P3LevelTileSpan *span = &level->tile_spans[i];
        const char *kind = p3_level_tile_kind(level, span->kind);
        for (uint16_t cell = 0u; cell < span->len; cell++) {
            int16_t x = (int16_t)((span->x + cell) * P3_TILE_SIZE - camera_x);
            int16_t y = (int16_t)(span->y * P3_TILE_SIZE);

            if (x >= P3_SCREEN_W || (int16_t)(x + P3_TILE_SIZE) <= 0 ||
                y >= P3_SCREEN_H || (int16_t)(y + P3_TILE_SIZE) <= 0) {
                continue;
            }
            if (!p3_render_push_tile(out, x, y, kind, tier_flags)) {
                return;
            }
        }
    }

    {
        int16_t x = (int16_t)(level->goal_x * P3_TILE_SIZE - camera_x);
        int16_t y = (int16_t)(level->goal_y * P3_TILE_SIZE);

        if (!(x >= P3_SCREEN_W || (int16_t)(x + P3_TILE_SIZE) <= 0 ||
              y >= P3_SCREEN_H || (int16_t)(y + P3_TILE_SIZE) <= 0)) {
            if (!p3_render_push_sprite(out, x, y, "flag", tier_flags)) {
                return;
            }
        }
    }

    for (uint16_t i = 0u; i < level->checkpoint_count; i++) {
        const P3LevelCheckpoint *checkpoint = &level->checkpoints[i];
        const char *id = game->active_checkpoint == i ? "checkpoint_active" : "checkpoint";
        int16_t x = (int16_t)(checkpoint->x * P3_TILE_SIZE - camera_x);
        int16_t y = (int16_t)(checkpoint->y * P3_TILE_SIZE);

        if (x >= P3_SCREEN_W || (int16_t)(x + P3_TILE_SIZE) <= 0 ||
            y >= P3_SCREEN_H || (int16_t)(y + P3_TILE_SIZE) <= 0) {
            continue;
        }
        if (!p3_render_push_sprite(out, x, y, id, tier_flags)) {
            return;
        }
    }

    for (uint16_t i = 0u; i < level->entity_count; i++) {
        const P3LevelEntity *entity = &level->entities[i];
        const char *kind = p3_level_entity_kind(level, entity->kind);
        const char *render_kind = kind;
        int16_t world_x;
        int16_t world_y;
        int16_t x;
        int16_t y;

        loaded_entity_position_at(game, entity, kind, i, game->frame, &world_x, &world_y);
        x = (int16_t)(world_x - camera_x);
        y = world_y;

        if (entity_is_collected(game, i) && entity_kind_is_collectible(kind)) {
            continue;
        }
        if (entity_is_defeated(game, i) && entity_kind_is_hazard(kind)) {
            continue;
        }
        if (x >= P3_SCREEN_W || (int16_t)(x + P3_TILE_SIZE) <= 0 ||
            y >= P3_SCREEN_H || (int16_t)(y + P3_TILE_SIZE) <= 0) {
            continue;
        }
        if (strcmp(kind, "question") == 0 && entity_is_activated(game, i)) {
            render_kind = "question_empty";
        }
        if (!p3_render_push_sprite(out, x, y, render_kind, tier_flags)) {
            return;
        }
    }
}

void p3_game_build_render_list(const P3Game *game, P3RenderList *out)
{
    char hud[32];
    uint16_t tier_flags = (uint16_t)game->fidelity_tier;

    p3_render_list_init(out);
    p3_render_push_clear(out, 0x4A7Fu);
    p3_render_push_rect(out, 0, 0, P3_SCREEN_W, P3_HUD_H, 0x0000u);
    snprintf(hud, sizeof(hud), "SC %06u TR %02u", (unsigned)game->score, (unsigned)game->treats);
    p3_render_push_text(out, 8, 4, hud, 0x7FFFu);

    if (game->level != 0 && game->level->loaded != 0u) {
        push_loaded_level(game, out, tier_flags);
    } else {
        push_tiny_scene(out, tier_flags);
    }

    p3_render_push_sprite(
        out,
        (int16_t)(game->player_x - game->camera_x),
        (int16_t)(game->player_y - game->camera_y),
        "munchii",
        tier_flags
    );
}

void p3_game_build_audio_list(const P3Game *game, P3AudioList *out)
{
    if (out == 0) {
        return;
    }
    if (game == 0) {
        p3_audio_list_init(out);
        return;
    }
    *out = game->audio;
}

uint32_t p3_game_state_hash(const P3Game *game)
{
    uint32_t hash = 2166136261u;
    hash = hash_u32(hash, game->frame);
    hash = hash_u32(hash, game->score);
    hash = hash_u16(hash, game->treats);
    hash = hash_u16(hash, (uint16_t)game->player_x);
    hash = hash_u16(hash, (uint16_t)game->player_y);
    hash = hash_u16(hash, (uint16_t)game->player_vx);
    hash = hash_u16(hash, (uint16_t)game->player_vy);
    hash = hash_u16(hash, (uint16_t)game->camera_x);
    hash = hash_u16(hash, (uint16_t)game->camera_y);
    hash = hash_byte(hash, game->player_on_ground);
    hash = hash_byte(hash, game->difficulty);
    if (game_has_loaded_level(game)) {
        hash = hash_u64(hash, game->collected_entities_mask);
        hash = hash_u64(hash, game->activated_entities_mask);
        hash = hash_u64(hash, game->defeated_entities_mask);
        hash = hash_byte(hash, game->goal_reached);
        hash = hash_byte(hash, game->flutter_unlocked);
        hash = hash_u32(hash, game->completion_frame);
        hash = hash_u16(hash, game->star_frames);
        hash = hash_u16(hash, (uint16_t)game->respawn_x);
        hash = hash_u16(hash, (uint16_t)game->respawn_y);
        hash = hash_u16(hash, game->active_checkpoint);
        hash = hash_u32(hash, game->respawn_count);
    }
    return hash;
}

const char *p3_game_fidelity_name(P3FidelityTier tier)
{
    switch (tier) {
    case P3_FIDELITY_GLYPH: return "glyph";
    case P3_FIDELITY_MONO: return "mono";
    case P3_FIDELITY_INDEXED: return "indexed";
    default: return "unknown";
    }
}
