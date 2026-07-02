#include "p3_shell.h"

#include <stdio.h>

#define P3_SHELL_PRIMARY_LEVEL_SLOT 0u

static P3FidelityTier shell_saved_tier(const P3SaveData *save)
{
    if (save->settings.default_tier >= (uint8_t)P3_FIDELITY_COUNT) {
        return P3_FIDELITY_INDEXED;
    }
    return (P3FidelityTier)save->settings.default_tier;
}

static void apply_save_settings(P3Shell *shell)
{
    p3_game_set_fidelity_tier(&shell->game, shell_saved_tier(&shell->save));
    p3_game_set_reduced_camera_motion(&shell->game, shell->save.settings.reduced_camera_motion);
    p3_game_set_difficulty(&shell->game, shell->save.settings.difficulty);
}

static void apply_level(P3Shell *shell)
{
    p3_game_set_level(&shell->game, shell->level);
}

static void copy_game_audio(P3Shell *shell)
{
    P3AudioList game_audio;

    if (shell->save.settings.sound_muted != 0u) {
        return;
    }

    p3_game_build_audio_list(&shell->game, &game_audio);
    for (uint32_t i = 0u; i < game_audio.count; i++) {
        const P3AudioEvent *event = &game_audio.events[i];

        if (event->type == P3_AUDIO_SFX) {
            (void)p3_audio_push_sfx(&shell->audio, event->id, event->volume, event->pan);
        }
    }
    if (game_audio.overflowed != 0u) {
        shell->audio.overflowed = 1u;
    }
}

static void shell_play_sfx(P3Shell *shell, const char *id)
{
    if (shell->save.settings.sound_muted != 0u) {
        return;
    }
    (void)p3_audio_push_sfx(&shell->audio, id, P3_AUDIO_VOLUME_MAX, 0);
}

static void reset_attract_game(P3Shell *shell)
{
    p3_game_init(&shell->game);
    apply_save_settings(shell);
    apply_level(shell);
}

static void boot_load_save(P3Shell *shell)
{
    P3SaveData loaded;

    p3_save_defaults(&shell->save);
    shell->storage_status = P3_STORAGE_NO_SAVE;

    if (shell->storage != 0) {
        shell->storage_status = p3_storage_load(shell->storage, &loaded);
        if (shell->storage_status == P3_STORAGE_OK) {
            shell->save = loaded;
        }
    }

    apply_save_settings(shell);
}

static int shell_can_idle_to_attract(const P3Shell *shell)
{
    switch (shell->state) {
    case P3_SHELL_TITLE:
    case P3_SHELL_MAIN_MENU:
    case P3_SHELL_SAVE_LOAD:
    case P3_SHELL_HIGH_SCORES:
        return 1;
    case P3_SHELL_OPTIONS:
        return shell->options_return_state != P3_SHELL_PAUSE;
    default:
        return 0;
    }
}

static void reset_idle(P3Shell *shell)
{
    shell->idle_frames = 0u;
}

static void reset_name_entry(P3Shell *shell)
{
    shell->name_entry[0] = 'R';
    shell->name_entry[1] = 'U';
    shell->name_entry[2] = 'N';
    shell->name_entry[3] = '\0';
    shell->name_entry_cursor = 0u;
}

static void record_selected_level_progress(P3Shell *shell)
{
    shell->save.progress.last_level_slot = P3_SHELL_PRIMARY_LEVEL_SLOT;
}

static void record_completed_level_progress(P3Shell *shell)
{
    record_selected_level_progress(shell);
    shell->save.progress.completed_level_mask |= (UINT32_C(1) << P3_SHELL_PRIMARY_LEVEL_SLOT);
}

static uint16_t progress_display_level(const P3Shell *shell)
{
    (void)shell;
    return (uint16_t)(P3_SHELL_PRIMARY_LEVEL_SLOT + 1u);
}

static int progress_primary_completed(const P3Shell *shell)
{
    return (shell->save.progress.completed_level_mask & (UINT32_C(1) << P3_SHELL_PRIMARY_LEVEL_SLOT)) != 0u;
}

static int preview_completed_rank(const P3Shell *shell, int32_t score, uint32_t *out_rank)
{
    P3ScoreTable preview = shell->save.scores;

    return p3_scores_insert_rank(&preview, score, "RUN", out_rank);
}

static void finish_name_entry(P3Shell *shell, const char *name)
{
    uint32_t rank = 0u;

    if (shell->completed_ranked != 0u &&
        p3_scores_insert_rank(&shell->save.scores, shell->completed_score, name, &rank)) {
        shell->completed_rank = rank;
    } else {
        shell->completed_ranked = 0u;
        shell->completed_rank = 0u;
    }
    shell->state = P3_SHELL_RUN_COMPLETE;
    reset_idle(shell);
}

static void go_title(P3Shell *shell)
{
    shell->state = P3_SHELL_TITLE;
    shell->menu_item = P3_MENU_START_GAME;
    shell->save_menu_item = P3_SAVE_MENU_SAVE;
    shell->save_retry_menu_item = P3_SAVE_MENU_LOAD;
    shell->attract_frames = 0u;
    shell->boot_status_visible = 0u;
    reset_idle(shell);
}

static void go_main_menu(P3Shell *shell)
{
    shell->state = P3_SHELL_MAIN_MENU;
    reset_idle(shell);
}

static void go_save_load(P3Shell *shell)
{
    shell->state = P3_SHELL_SAVE_LOAD;
    shell->save_menu_item = P3_SAVE_MENU_SAVE;
    shell->save_retry_menu_item = P3_SAVE_MENU_LOAD;
    reset_idle(shell);
}

static void go_options(P3Shell *shell, P3ShellState return_state)
{
    shell->state = P3_SHELL_OPTIONS;
    shell->options_menu_item = P3_OPTIONS_MENU_FIDELITY;
    shell->options_return_state = return_state;
    reset_idle(shell);
}

static void return_from_options(P3Shell *shell)
{
    if (shell->options_return_state == P3_SHELL_PAUSE) {
        shell->state = P3_SHELL_PAUSE;
        reset_idle(shell);
        return;
    }
    go_main_menu(shell);
}

static void start_gameplay(P3Shell *shell)
{
    record_selected_level_progress(shell);
    p3_game_init(&shell->game);
    apply_save_settings(shell);
    apply_level(shell);
    shell->boot_status_visible = 0u;
    shell->completed_ranked = 0u;
    shell->completed_rank = 0u;
    shell->completion_save_attempted = 0u;
    shell->pause_save_attempted = 0u;
    shell->state = P3_SHELL_GAMEPLAY;
    reset_idle(shell);
}

static void enter_attract(P3Shell *shell)
{
    shell->state = P3_SHELL_ATTRACT;
    shell->attract_frames = 0u;
    shell->boot_status_visible = 0u;
    reset_attract_game(shell);
    reset_idle(shell);
}

static void step_idle_timer(P3Shell *shell, const P3Input *input)
{
    if (!shell_can_idle_to_attract(shell)) {
        reset_idle(shell);
        return;
    }

    if (p3_input_any_pressed(input)) {
        reset_idle(shell);
        return;
    }

    if (shell->idle_frames < P3_SHELL_ATTRACT_IDLE_FRAMES) {
        shell->idle_frames++;
    }
    if (shell->idle_frames >= P3_SHELL_ATTRACT_IDLE_FRAMES) {
        enter_attract(shell);
    }
}

void p3_shell_init(P3Shell *shell)
{
    p3_shell_init_with_storage(shell, 0);
}

void p3_shell_init_with_storage(P3Shell *shell, P3Storage *storage)
{
    shell->state = P3_SHELL_BOOT;
    shell->menu_item = P3_MENU_START_GAME;
    shell->save_menu_item = P3_SAVE_MENU_SAVE;
    shell->save_retry_menu_item = P3_SAVE_MENU_LOAD;
    shell->options_menu_item = P3_OPTIONS_MENU_FIDELITY;
    shell->options_return_state = P3_SHELL_MAIN_MENU;
    shell->debug_overlay_enabled = 0u;
    shell->idle_frames = 0u;
    shell->attract_frames = 0u;
    shell->boot_status_visible = 0u;
    shell->completed_score = 0;
    shell->completed_frame = 0u;
    shell->completed_ranked = 0u;
    shell->completed_rank = 0u;
    shell->completion_save_attempted = 0u;
    shell->pause_save_attempted = 0u;
    reset_name_entry(shell);
    p3_game_init(&shell->game);
    p3_audio_list_init(&shell->audio);
    shell->level = 0;
    p3_save_defaults(&shell->save);
    shell->storage = storage;
    shell->storage_status = P3_STORAGE_NO_SAVE;
    shell->debug_stats.memory_high_water_bytes = 0u;
    shell->debug_stats.vram_pages_used = 0u;
    shell->debug_stats.last_fatal_code = 0u;
}

void p3_shell_set_level(P3Shell *shell, const P3Level *level)
{
    if (shell == 0) {
        return;
    }
    shell->level = (level != 0 && level->loaded != 0u) ? level : 0;
    apply_level(shell);
}

void p3_shell_set_debug_stats(P3Shell *shell, const P3DebugStats *stats)
{
    if (shell == 0) {
        return;
    }
    if (stats == 0) {
        shell->debug_stats.memory_high_water_bytes = 0u;
        shell->debug_stats.vram_pages_used = 0u;
        shell->debug_stats.last_fatal_code = 0u;
        return;
    }
    shell->debug_stats = *stats;
}

static void load_save_from_storage(P3Shell *shell)
{
    P3SaveData loaded;

    shell->storage_status = p3_storage_load(shell->storage, &loaded);
    if (shell->storage_status == P3_STORAGE_OK) {
        shell->save = loaded;
        apply_save_settings(shell);
    }
}

static void perform_save_load_action(P3Shell *shell, P3SaveMenuItem action)
{
    switch (action) {
    case P3_SAVE_MENU_SAVE:
        shell->storage_status = p3_storage_save(shell->storage, &shell->save);
        return;
    case P3_SAVE_MENU_LOAD:
        load_save_from_storage(shell);
        return;
    default:
        return;
    }
}

static void step_save_load(P3Shell *shell, const P3Input *input)
{
    if ((input->pressed & P3_BUTTON_DOWN) != 0u) {
        shell->save_menu_item = (P3SaveMenuItem)((shell->save_menu_item + 1) % P3_SAVE_MENU_COUNT);
        shell_play_sfx(shell, P3_AUDIO_SFX_UI_MOVE);
        reset_idle(shell);
        return;
    }
    if ((input->pressed & P3_BUTTON_UP) != 0u) {
        shell->save_menu_item = (P3SaveMenuItem)((shell->save_menu_item + P3_SAVE_MENU_COUNT - 1) % P3_SAVE_MENU_COUNT);
        shell_play_sfx(shell, P3_AUDIO_SFX_UI_MOVE);
        reset_idle(shell);
        return;
    }
    if ((input->pressed & P3_BUTTON_CIRCLE) != 0u) {
        shell_play_sfx(shell, P3_AUDIO_SFX_UI_BACK);
        go_main_menu(shell);
        return;
    }
    if ((input->pressed & P3_BUTTON_CROSS) != 0u) {
        shell_play_sfx(shell, P3_AUDIO_SFX_UI_CONFIRM);
        switch (shell->save_menu_item) {
        case P3_SAVE_MENU_SAVE:
            shell->save_retry_menu_item = P3_SAVE_MENU_SAVE;
            perform_save_load_action(shell, P3_SAVE_MENU_SAVE);
            break;
        case P3_SAVE_MENU_LOAD:
            shell->save_retry_menu_item = P3_SAVE_MENU_LOAD;
            perform_save_load_action(shell, P3_SAVE_MENU_LOAD);
            break;
        case P3_SAVE_MENU_RETRY:
            perform_save_load_action(shell, shell->save_retry_menu_item);
            break;
        case P3_SAVE_MENU_CONTINUE:
            go_main_menu(shell);
            return;
        default:
            break;
        }
        reset_idle(shell);
        return;
    }
}

static void cycle_fidelity(P3Shell *shell, int direction)
{
    int tier = (int)shell->game.fidelity_tier;

    if (tier < 0 || tier >= (int)P3_FIDELITY_COUNT) {
        tier = (int)P3_FIDELITY_INDEXED;
    }
    tier += direction;
    if (tier < 0) {
        tier = (int)P3_FIDELITY_COUNT - 1;
    } else if (tier >= (int)P3_FIDELITY_COUNT) {
        tier = 0;
    }

    p3_game_set_fidelity_tier(&shell->game, (P3FidelityTier)tier);
    shell->save.settings.default_tier = (uint8_t)shell->game.fidelity_tier;
}

static void cycle_difficulty(P3Shell *shell, int direction)
{
    int difficulty = (int)shell->save.settings.difficulty;

    if (difficulty < 0 || difficulty > 2) {
        difficulty = 1;
    }
    difficulty += direction;
    if (difficulty < 0) {
        difficulty = 2;
    } else if (difficulty > 2) {
        difficulty = 0;
    }

    shell->save.settings.difficulty = (uint8_t)difficulty;
    p3_game_set_difficulty(&shell->game, shell->save.settings.difficulty);
}

static void cycle_control_scheme(P3Shell *shell)
{
    uint8_t scheme = shell->save.settings.control_scheme == (uint8_t)P3_CONTROL_SCHEME_SQUARE_JUMP
                         ? (uint8_t)P3_CONTROL_SCHEME_SQUARE_JUMP
                         : (uint8_t)P3_CONTROL_SCHEME_CROSS_JUMP;

    if (scheme == (uint8_t)P3_CONTROL_SCHEME_SQUARE_JUMP) {
        shell->save.settings.control_scheme = (uint8_t)P3_CONTROL_SCHEME_CROSS_JUMP;
        return;
    }
    shell->save.settings.control_scheme = (uint8_t)P3_CONTROL_SCHEME_SQUARE_JUMP;
}

static void cycle_camera_motion(P3Shell *shell)
{
    shell->save.settings.reduced_camera_motion = shell->save.settings.reduced_camera_motion == 0u ? 1u : 0u;
    p3_game_set_reduced_camera_motion(&shell->game, shell->save.settings.reduced_camera_motion);
}

static void step_options(P3Shell *shell, const P3Input *input)
{
    if ((input->pressed & P3_BUTTON_CIRCLE) != 0u) {
        shell_play_sfx(shell, P3_AUDIO_SFX_UI_BACK);
        return_from_options(shell);
        return;
    }
    if ((input->pressed & P3_BUTTON_DOWN) != 0u) {
        shell->options_menu_item = (P3OptionsMenuItem)((shell->options_menu_item + 1) % P3_OPTIONS_MENU_COUNT);
        shell_play_sfx(shell, P3_AUDIO_SFX_UI_MOVE);
        reset_idle(shell);
        return;
    }
    if ((input->pressed & P3_BUTTON_UP) != 0u) {
        shell->options_menu_item = (P3OptionsMenuItem)((shell->options_menu_item + P3_OPTIONS_MENU_COUNT - 1) % P3_OPTIONS_MENU_COUNT);
        shell_play_sfx(shell, P3_AUDIO_SFX_UI_MOVE);
        reset_idle(shell);
        return;
    }
    if ((input->pressed & (P3_BUTTON_RIGHT | P3_BUTTON_CROSS)) != 0u) {
        if (shell->options_menu_item == P3_OPTIONS_MENU_SOUND) {
            shell->save.settings.sound_muted = shell->save.settings.sound_muted == 0u ? 1u : 0u;
            shell_play_sfx(shell, P3_AUDIO_SFX_UI_CONFIRM);
            reset_idle(shell);
            return;
        }
        if (shell->options_menu_item == P3_OPTIONS_MENU_DIFFICULTY) {
            cycle_difficulty(shell, 1);
            shell_play_sfx(shell, P3_AUDIO_SFX_UI_MOVE);
            reset_idle(shell);
            return;
        }
        if (shell->options_menu_item == P3_OPTIONS_MENU_CONTROLS) {
            cycle_control_scheme(shell);
            shell_play_sfx(shell, P3_AUDIO_SFX_UI_MOVE);
            reset_idle(shell);
            return;
        }
        if (shell->options_menu_item == P3_OPTIONS_MENU_CAMERA) {
            cycle_camera_motion(shell);
            shell_play_sfx(shell, P3_AUDIO_SFX_UI_MOVE);
            reset_idle(shell);
            return;
        }
        cycle_fidelity(shell, 1);
        shell_play_sfx(shell, P3_AUDIO_SFX_UI_MOVE);
        reset_idle(shell);
        return;
    }
    if ((input->pressed & P3_BUTTON_LEFT) != 0u) {
        if (shell->options_menu_item == P3_OPTIONS_MENU_SOUND) {
            shell->save.settings.sound_muted = shell->save.settings.sound_muted == 0u ? 1u : 0u;
            shell_play_sfx(shell, P3_AUDIO_SFX_UI_CONFIRM);
            reset_idle(shell);
            return;
        }
        if (shell->options_menu_item == P3_OPTIONS_MENU_DIFFICULTY) {
            cycle_difficulty(shell, -1);
            shell_play_sfx(shell, P3_AUDIO_SFX_UI_MOVE);
            reset_idle(shell);
            return;
        }
        if (shell->options_menu_item == P3_OPTIONS_MENU_CONTROLS) {
            cycle_control_scheme(shell);
            shell_play_sfx(shell, P3_AUDIO_SFX_UI_MOVE);
            reset_idle(shell);
            return;
        }
        if (shell->options_menu_item == P3_OPTIONS_MENU_CAMERA) {
            cycle_camera_motion(shell);
            shell_play_sfx(shell, P3_AUDIO_SFX_UI_MOVE);
            reset_idle(shell);
            return;
        }
        cycle_fidelity(shell, -1);
        shell_play_sfx(shell, P3_AUDIO_SFX_UI_MOVE);
        reset_idle(shell);
        return;
    }
}

static uint32_t attract_replay_held(uint32_t frame)
{
    uint32_t phase = frame % 240u;
    uint32_t held = 0u;

    if (phase < 108u) {
        held |= P3_BUTTON_RIGHT;
    } else if (phase < 162u) {
        held |= P3_BUTTON_LEFT;
    }

    if (phase == 12u || phase == 84u || phase == 156u) {
        held |= P3_BUTTON_CROSS;
    }

    return held;
}

static void step_attract(P3Shell *shell, const P3Input *input)
{
    uint32_t held;
    uint32_t previous_held;
    P3Input replay;

    if (p3_input_any_pressed(input)) {
        shell_play_sfx(shell, P3_AUDIO_SFX_UI_BACK);
        go_title(shell);
        return;
    }

    held = attract_replay_held(shell->attract_frames);
    previous_held = shell->attract_frames == 0u ? 0u : attract_replay_held(shell->attract_frames - 1u);
    replay.held = held;
    replay.pressed = held & ~previous_held;
    replay.released = previous_held & ~held;

    p3_game_step(&shell->game, &replay);
    copy_game_audio(shell);
    shell->attract_frames++;
    if (shell->attract_frames >= P3_SHELL_ATTRACT_LOOP_FRAMES) {
        shell->attract_frames = 0u;
        reset_attract_game(shell);
    }
}

static void cycle_name_entry_letter(P3Shell *shell, int direction)
{
    uint8_t slot = shell->name_entry_cursor;
    int letter;

    if (slot >= P3_SCORE_NAME_LEN) {
        slot = 0u;
        shell->name_entry_cursor = 0u;
    }

    letter = (int)shell->name_entry[slot];
    if (letter < 'A' || letter > 'Z') {
        letter = 'A';
    }
    letter = (letter - 'A') + direction;
    if (letter < 0) {
        letter = 25;
    } else if (letter > 25) {
        letter = 0;
    }
    shell->name_entry[slot] = (char)('A' + letter);
}

static void move_name_entry_cursor(P3Shell *shell, int direction)
{
    int cursor = (int)shell->name_entry_cursor;

    if (cursor < 0 || cursor >= (int)P3_SCORE_NAME_LEN) {
        cursor = 0;
    }
    cursor += direction;
    if (cursor < 0) {
        cursor = (int)P3_SCORE_NAME_LEN - 1;
    } else if (cursor >= (int)P3_SCORE_NAME_LEN) {
        cursor = 0;
    }
    shell->name_entry_cursor = (uint8_t)cursor;
}

static void step_name_entry(P3Shell *shell, const P3Input *input)
{
    if ((input->pressed & P3_BUTTON_UP) != 0u) {
        cycle_name_entry_letter(shell, 1);
        shell_play_sfx(shell, P3_AUDIO_SFX_UI_MOVE);
        reset_idle(shell);
        return;
    }
    if ((input->pressed & P3_BUTTON_DOWN) != 0u) {
        cycle_name_entry_letter(shell, -1);
        shell_play_sfx(shell, P3_AUDIO_SFX_UI_MOVE);
        reset_idle(shell);
        return;
    }
    if ((input->pressed & P3_BUTTON_RIGHT) != 0u) {
        move_name_entry_cursor(shell, 1);
        shell_play_sfx(shell, P3_AUDIO_SFX_UI_MOVE);
        reset_idle(shell);
        return;
    }
    if ((input->pressed & P3_BUTTON_LEFT) != 0u) {
        move_name_entry_cursor(shell, -1);
        shell_play_sfx(shell, P3_AUDIO_SFX_UI_MOVE);
        reset_idle(shell);
        return;
    }
    if ((input->pressed & (P3_BUTTON_CROSS | P3_BUTTON_START)) != 0u) {
        finish_name_entry(shell, shell->name_entry);
        shell_play_sfx(shell, P3_AUDIO_SFX_UI_CONFIRM);
        return;
    }
    if ((input->pressed & P3_BUTTON_CIRCLE) != 0u) {
        finish_name_entry(shell, "RUN");
        shell_play_sfx(shell, P3_AUDIO_SFX_UI_BACK);
        return;
    }
    reset_idle(shell);
}

static void complete_gameplay_run(P3Shell *shell)
{
    int32_t score = INT32_MAX;

    if (shell->game.score <= (uint32_t)INT32_MAX) {
        score = (int32_t)shell->game.score;
    }

    shell->completed_rank = 0u;
    shell->completed_ranked = preview_completed_rank(shell, score, &shell->completed_rank) ? 1u : 0u;
    shell->completed_score = score;
    shell->completed_frame = shell->game.completion_frame;
    shell->completion_save_attempted = 0u;
    record_completed_level_progress(shell);
    if (shell->completed_ranked != 0u) {
        reset_name_entry(shell);
        shell->state = P3_SHELL_NAME_ENTRY;
    } else {
        shell->state = P3_SHELL_RUN_COMPLETE;
    }
    reset_idle(shell);
}

static P3Input gameplay_input_for_settings(const P3Shell *shell, const P3Input *input)
{
    P3Input mapped = *input;

    if (shell->save.settings.control_scheme != (uint8_t)P3_CONTROL_SCHEME_SQUARE_JUMP) {
        return mapped;
    }

    mapped.held &= ~(uint32_t)(P3_BUTTON_CROSS | P3_BUTTON_SQUARE);
    mapped.pressed &= ~(uint32_t)(P3_BUTTON_CROSS | P3_BUTTON_SQUARE);
    mapped.released &= ~(uint32_t)(P3_BUTTON_CROSS | P3_BUTTON_SQUARE);

    if ((input->held & P3_BUTTON_SQUARE) != 0u) {
        mapped.held |= P3_BUTTON_CROSS;
    }
    if ((input->pressed & P3_BUTTON_SQUARE) != 0u) {
        mapped.pressed |= P3_BUTTON_CROSS;
    }
    if ((input->released & P3_BUTTON_SQUARE) != 0u) {
        mapped.released |= P3_BUTTON_CROSS;
    }

    return mapped;
}

void p3_shell_step(P3Shell *shell, const P3Input *input)
{
    p3_audio_list_init(&shell->audio);

    if ((input->pressed & P3_BUTTON_SELECT) != 0u) {
        shell->debug_overlay_enabled = shell->debug_overlay_enabled == 0u ? 1u : 0u;
    }

    switch (shell->state) {
    case P3_SHELL_BOOT:
        boot_load_save(shell);
        go_title(shell);
        shell->boot_status_visible = 1u;
        return;

    case P3_SHELL_TITLE:
        if (p3_input_any_pressed(input)) {
            shell->boot_status_visible = 0u;
        }
        if ((input->pressed & (P3_BUTTON_CROSS | P3_BUTTON_START)) != 0u) {
            shell->state = P3_SHELL_MAIN_MENU;
            shell->menu_item = P3_MENU_START_GAME;
            shell_play_sfx(shell, P3_AUDIO_SFX_UI_CONFIRM);
            reset_idle(shell);
            return;
        }
        break;

    case P3_SHELL_MAIN_MENU:
        if ((input->pressed & P3_BUTTON_DOWN) != 0u) {
            shell->menu_item = (P3MenuItem)((shell->menu_item + 1) % P3_MENU_COUNT);
            shell_play_sfx(shell, P3_AUDIO_SFX_UI_MOVE);
            reset_idle(shell);
            return;
        }
        if ((input->pressed & P3_BUTTON_UP) != 0u) {
            shell->menu_item = (P3MenuItem)((shell->menu_item + P3_MENU_COUNT - 1) % P3_MENU_COUNT);
            shell_play_sfx(shell, P3_AUDIO_SFX_UI_MOVE);
            reset_idle(shell);
            return;
        }
        if ((input->pressed & P3_BUTTON_CIRCLE) != 0u) {
            shell_play_sfx(shell, P3_AUDIO_SFX_UI_BACK);
            go_title(shell);
            return;
        }
        if ((input->pressed & P3_BUTTON_CROSS) != 0u) {
            shell_play_sfx(shell, P3_AUDIO_SFX_UI_CONFIRM);
            switch (shell->menu_item) {
            case P3_MENU_START_GAME:
                start_gameplay(shell);
                return;
            case P3_MENU_CONTINUE_GAME:
                start_gameplay(shell);
                return;
            case P3_MENU_LOAD_GAME:
                go_save_load(shell);
                return;
            case P3_MENU_HIGH_SCORES:
                shell->state = P3_SHELL_HIGH_SCORES;
                break;
            case P3_MENU_OPTIONS:
                go_options(shell, P3_SHELL_MAIN_MENU);
                return;
            default:
                shell->state = P3_SHELL_TITLE;
                break;
            }
            reset_idle(shell);
            return;
        }
        break;

    case P3_SHELL_SAVE_LOAD:
        step_save_load(shell, input);
        step_idle_timer(shell, input);
        return;

    case P3_SHELL_HIGH_SCORES:
        if ((input->pressed & P3_BUTTON_CIRCLE) != 0u) {
            shell_play_sfx(shell, P3_AUDIO_SFX_UI_BACK);
            go_main_menu(shell);
            return;
        }
        break;

    case P3_SHELL_OPTIONS:
        step_options(shell, input);
        step_idle_timer(shell, input);
        return;

    case P3_SHELL_ATTRACT:
        step_attract(shell, input);
        return;

    case P3_SHELL_NAME_ENTRY:
        step_name_entry(shell, input);
        return;

    case P3_SHELL_RUN_COMPLETE:
        if ((input->pressed & P3_BUTTON_SQUARE) != 0u) {
            shell->storage_status = p3_storage_save(shell->storage, &shell->save);
            shell->completion_save_attempted = 1u;
            shell_play_sfx(shell, P3_AUDIO_SFX_UI_CONFIRM);
            reset_idle(shell);
            return;
        }
        if ((input->pressed & P3_BUTTON_CROSS) != 0u) {
            shell->state = P3_SHELL_HIGH_SCORES;
            shell_play_sfx(shell, P3_AUDIO_SFX_UI_CONFIRM);
            reset_idle(shell);
            return;
        }
        if ((input->pressed & P3_BUTTON_START) != 0u) {
            shell_play_sfx(shell, P3_AUDIO_SFX_UI_CONFIRM);
            start_gameplay(shell);
            return;
        }
        if ((input->pressed & P3_BUTTON_CIRCLE) != 0u) {
            shell_play_sfx(shell, P3_AUDIO_SFX_UI_BACK);
            go_title(shell);
            return;
        }
        reset_idle(shell);
        return;

    case P3_SHELL_GAMEPLAY: {
        P3Input game_input;

        if ((input->pressed & P3_BUTTON_START) != 0u) {
            shell->state = P3_SHELL_PAUSE;
            shell->pause_save_attempted = 0u;
            shell_play_sfx(shell, P3_AUDIO_SFX_UI_CONFIRM);
            reset_idle(shell);
            return;
        }
        game_input = gameplay_input_for_settings(shell, input);
        p3_game_step(&shell->game, &game_input);
        copy_game_audio(shell);
        if (shell->game.goal_reached != 0u) {
            complete_gameplay_run(shell);
            return;
        }
        reset_idle(shell);
        return;
    }

    case P3_SHELL_PAUSE:
        if ((input->pressed & P3_BUTTON_START) != 0u) {
            shell->state = P3_SHELL_GAMEPLAY;
            shell_play_sfx(shell, P3_AUDIO_SFX_UI_CONFIRM);
        } else if ((input->pressed & P3_BUTTON_CROSS) != 0u) {
            shell_play_sfx(shell, P3_AUDIO_SFX_UI_CONFIRM);
            start_gameplay(shell);
            return;
        } else if ((input->pressed & P3_BUTTON_TRIANGLE) != 0u) {
            shell_play_sfx(shell, P3_AUDIO_SFX_UI_CONFIRM);
            go_options(shell, P3_SHELL_PAUSE);
            return;
        } else if ((input->pressed & P3_BUTTON_SQUARE) != 0u) {
            shell->storage_status = p3_storage_save(shell->storage, &shell->save);
            shell->pause_save_attempted = 1u;
            shell_play_sfx(shell, P3_AUDIO_SFX_UI_CONFIRM);
        } else if ((input->pressed & P3_BUTTON_CIRCLE) != 0u) {
            shell_play_sfx(shell, P3_AUDIO_SFX_UI_BACK);
            go_title(shell);
            return;
        }
        reset_idle(shell);
        return;
    }

    step_idle_timer(shell, input);
}

P3StorageStatus p3_shell_last_storage_status(const P3Shell *shell)
{
    return shell->storage_status;
}

void p3_shell_build_audio_list(const P3Shell *shell, P3AudioList *out)
{
    if (out == 0) {
        return;
    }
    if (shell == 0) {
        p3_audio_list_init(out);
        return;
    }
    *out = shell->audio;
}

static void push_high_scores(const P3Shell *shell, P3RenderList *out)
{
    if (shell->save.scores.count == 0u) {
        p3_render_push_text(out, 16, 88, "NO RECORDS", 0x4210u);
        return;
    }

    for (uint32_t i = 0u; i < shell->save.scores.count; i++) {
        const P3ScoreEntry *entry = p3_scores_entry(&shell->save.scores, i);
        char row[32];
        if (entry != 0) {
            snprintf(row, sizeof(row), "%u %s %06ld", (unsigned)(i + 1u), entry->name, (long)entry->value);
            p3_render_push_text(out, 16, (int16_t)(88 + (int16_t)i * 12), row, 0x7FFFu);
        }
    }
}

static const char *fidelity_render_label(P3FidelityTier tier)
{
    switch (tier) {
    case P3_FIDELITY_GLYPH: return "TIER GLYPH";
    case P3_FIDELITY_MONO: return "TIER MONO";
    case P3_FIDELITY_INDEXED: return "TIER INDEXED";
    default: return "TIER INDEXED";
    }
}

static const char *difficulty_render_label(uint8_t difficulty)
{
    switch (difficulty) {
    case 0u: return "DIFF EASY";
    case 2u: return "DIFF HARD";
    default: return "DIFF NORMAL";
    }
}

static const char *control_render_label(uint8_t control_scheme)
{
    switch (control_scheme) {
    case (uint8_t)P3_CONTROL_SCHEME_SQUARE_JUMP: return "JUMP SQUARE";
    default: return "JUMP CROSS";
    }
}

static const char *camera_motion_render_label(uint8_t reduced_camera_motion)
{
    return reduced_camera_motion == 0u ? "CAM FOLLOW" : "CAM LOCK";
}

static void push_progress_summary(const P3Shell *shell, P3RenderList *out, int16_t x, int16_t y)
{
    char row[32];

    snprintf(row, sizeof(row), "PROGRESS L%02u", (unsigned)progress_display_level(shell));
    p3_render_push_text(out, x, y, row, 0x4210u);
    snprintf(row, sizeof(row), "CLEAR %s", progress_primary_completed(shell) ? "YES" : "NO");
    p3_render_push_text(out, x, (int16_t)(y + 12), row, 0x4210u);
}

static void push_debug_overlay(const P3Shell *shell, P3RenderList *out, uint32_t base_command_count)
{
    char row[32];

    if (shell->debug_overlay_enabled == 0u) {
        return;
    }

    snprintf(row, sizeof(row), "DBG F%06lu C%03lu", (unsigned long)shell->game.frame, (unsigned long)base_command_count);
    p3_render_push_text(out, 168, 4, row, 0x7FE0u);

    snprintf(row, sizeof(row), "%s CAM%04d", fidelity_render_label(shell->game.fidelity_tier), (int)shell->game.camera_x);
    p3_render_push_text(out, 168, 16, row, 0x7FE0u);

    snprintf(
        row,
        sizeof(row),
        "MEM%06lu VR%03u",
        (unsigned long)shell->debug_stats.memory_high_water_bytes,
        (unsigned)shell->debug_stats.vram_pages_used
    );
    p3_render_push_text(out, 168, 28, row, 0x7FE0u);

    snprintf(row, sizeof(row), "FATAL%04X", (unsigned)shell->debug_stats.last_fatal_code);
    p3_render_push_text(out, 168, 40, row, 0x7FE0u);
}

static void push_run_complete(const P3Shell *shell, P3RenderList *out)
{
    char row[32];

    p3_render_push_text(out, 16, 64, "RUN COMPLETE", 0x7FFFu);
    snprintf(row, sizeof(row), "SCORE %06ld", (long)shell->completed_score);
    p3_render_push_text(out, 16, 88, row, 0x7FE0u);
    snprintf(row, sizeof(row), "FRAME %06lu", (unsigned long)shell->completed_frame);
    p3_render_push_text(out, 16, 104, row, 0x4210u);
    if (shell->completed_ranked != 0u) {
        snprintf(row, sizeof(row), "RANK %02lu", (unsigned long)shell->completed_rank);
    } else {
        snprintf(row, sizeof(row), "RANK --");
    }
    p3_render_push_text(out, 16, 120, row, 0x4210u);
    if (shell->completion_save_attempted != 0u) {
        snprintf(row, sizeof(row), "SAVE %s", p3_storage_status_name(shell->storage_status));
        p3_render_push_text(out, 16, 136, row, 0x4210u);
    }
    p3_render_push_text(out, 16, 152, "SQUARE SAVE", 0x7FFFu);
    p3_render_push_text(out, 16, 168, "CROSS SCORES", 0x7FFFu);
    p3_render_push_text(out, 16, 184, "START RETRY", 0x7FFFu);
    p3_render_push_text(out, 16, 200, "CIRCLE TITLE", 0x7FFFu);
}

static void push_name_entry(const P3Shell *shell, P3RenderList *out)
{
    char row[32];
    char cursor[6] = "     ";
    uint8_t slot = shell->name_entry_cursor;

    if (slot >= P3_SCORE_NAME_LEN) {
        slot = 0u;
    }

    p3_render_push_text(out, 16, 64, "ENTER INITIALS", 0x7FFFu);
    snprintf(row, sizeof(row), "SCORE %06ld", (long)shell->completed_score);
    p3_render_push_text(out, 16, 88, row, 0x7FE0u);
    snprintf(row, sizeof(row), "RANK %02lu", (unsigned long)shell->completed_rank);
    p3_render_push_text(out, 16, 104, row, 0x4210u);
    snprintf(row, sizeof(row), "%c %c %c", shell->name_entry[0], shell->name_entry[1], shell->name_entry[2]);
    p3_render_push_text(out, 16, 128, row, 0x7FFFu);
    cursor[slot * 2u] = '^';
    p3_render_push_text(out, 16, 140, cursor, 0x7FE0u);
    p3_render_push_text(out, 16, 164, "CROSS OK", 0x7FFFu);
    p3_render_push_text(out, 16, 180, "CIRCLE RUN", 0x7FFFu);
}

const char *p3_shell_state_name(P3ShellState state)
{
    switch (state) {
    case P3_SHELL_BOOT: return "boot";
    case P3_SHELL_TITLE: return "title";
    case P3_SHELL_MAIN_MENU: return "main_menu";
    case P3_SHELL_SAVE_LOAD: return "save_load";
    case P3_SHELL_HIGH_SCORES: return "high_scores";
    case P3_SHELL_OPTIONS: return "options";
    case P3_SHELL_ATTRACT: return "attract";
    case P3_SHELL_NAME_ENTRY: return "name_entry";
    case P3_SHELL_RUN_COMPLETE: return "run_complete";
    case P3_SHELL_GAMEPLAY: return "gameplay";
    case P3_SHELL_PAUSE: return "pause";
    default: return "unknown";
    }
}

void p3_shell_build_render_list(const P3Shell *shell, P3RenderList *out)
{
    uint32_t base_command_count;
    char row[32];

    p3_render_list_init(out);
    p3_render_push_clear(out, 0x0000u);
    p3_render_push_text(out, 16, 16, "PSPSPS ENGINE", 0x7FFFu);

    switch (shell->state) {
    case P3_SHELL_BOOT:
        p3_render_push_text(out, 16, 48, "BOOT", 0x4210u);
        break;
    case P3_SHELL_TITLE:
        p3_render_push_text(out, 16, 96, "PRESS CROSS", 0x7FE0u);
        if (shell->boot_status_visible != 0u) {
            char row[32];
            snprintf(row, sizeof(row), "BOOT LOAD %s", p3_storage_status_name(shell->storage_status));
            p3_render_push_text(out, 16, 120, row, 0x4210u);
        }
        break;
    case P3_SHELL_MAIN_MENU:
        p3_render_push_text(out, 16, 56, shell->menu_item == P3_MENU_START_GAME ? "> START" : "  START", 0x7FFFu);
        snprintf(
            row,
            sizeof(row),
            "%s CONTINUE L%02u",
            shell->menu_item == P3_MENU_CONTINUE_GAME ? ">" : " ",
            (unsigned)progress_display_level(shell)
        );
        p3_render_push_text(out, 16, 72, row, 0x7FFFu);
        p3_render_push_text(out, 16, 88, shell->menu_item == P3_MENU_LOAD_GAME ? "> LOAD" : "  LOAD", 0x7FFFu);
        p3_render_push_text(out, 16, 104, shell->menu_item == P3_MENU_HIGH_SCORES ? "> SCORES" : "  SCORES", 0x7FFFu);
        p3_render_push_text(out, 16, 120, shell->menu_item == P3_MENU_OPTIONS ? "> OPTIONS" : "  OPTIONS", 0x7FFFu);
        push_progress_summary(shell, out, 16, 148);
        break;
    case P3_SHELL_SAVE_LOAD:
        p3_render_push_text(out, 16, 64, "SAVE / LOAD", 0x7FFFu);
        p3_render_push_text(out, 16, 88, shell->save_menu_item == P3_SAVE_MENU_SAVE ? "> SAVE" : "  SAVE", 0x7FFFu);
        p3_render_push_text(out, 16, 104, shell->save_menu_item == P3_SAVE_MENU_LOAD ? "> LOAD" : "  LOAD", 0x7FFFu);
        p3_render_push_text(out, 16, 120, shell->save_menu_item == P3_SAVE_MENU_RETRY ? "> RETRY" : "  RETRY", 0x7FFFu);
        p3_render_push_text(out, 16, 136, shell->save_menu_item == P3_SAVE_MENU_CONTINUE ? "> CONTINUE" : "  CONTINUE", 0x7FFFu);
        p3_render_push_text(out, 16, 168, p3_storage_status_name(shell->storage_status), 0x4210u);
        push_progress_summary(shell, out, 16, 184);
        break;
    case P3_SHELL_HIGH_SCORES:
        p3_render_push_text(out, 16, 64, "HIGH SCORES", 0x7FFFu);
        push_high_scores(shell, out);
        break;
    case P3_SHELL_OPTIONS:
        p3_render_push_text(out, 16, 64, "OPTIONS", 0x7FFFu);
        p3_render_push_text(out, 16, 88, shell->options_menu_item == P3_OPTIONS_MENU_FIDELITY ? ">" : " ", 0x7FFFu);
        p3_render_push_text(out, 32, 88, fidelity_render_label(shell->game.fidelity_tier), 0x4210u);
        p3_render_push_text(out, 16, 104, shell->options_menu_item == P3_OPTIONS_MENU_SOUND ? ">" : " ", 0x7FFFu);
        p3_render_push_text(out, 32, 104, shell->save.settings.sound_muted != 0u ? "SOUND OFF" : "SOUND ON", 0x4210u);
        p3_render_push_text(out, 16, 120, shell->options_menu_item == P3_OPTIONS_MENU_CONTROLS ? ">" : " ", 0x7FFFu);
        p3_render_push_text(out, 32, 120, control_render_label(shell->save.settings.control_scheme), 0x4210u);
        p3_render_push_text(out, 16, 136, shell->options_menu_item == P3_OPTIONS_MENU_CAMERA ? ">" : " ", 0x7FFFu);
        p3_render_push_text(out, 32, 136, camera_motion_render_label(shell->save.settings.reduced_camera_motion), 0x4210u);
        p3_render_push_text(out, 16, 152, shell->options_menu_item == P3_OPTIONS_MENU_DIFFICULTY ? ">" : " ", 0x7FFFu);
        p3_render_push_text(out, 32, 152, difficulty_render_label(shell->save.settings.difficulty), 0x4210u);
        break;
    case P3_SHELL_ATTRACT:
        p3_game_build_render_list(&shell->game, out);
        p3_render_push_text(out, 16, 24, "ATTRACT MODE", 0x7FE0u);
        break;
    case P3_SHELL_NAME_ENTRY:
        push_name_entry(shell, out);
        break;
    case P3_SHELL_RUN_COMPLETE:
        push_run_complete(shell, out);
        break;
    case P3_SHELL_GAMEPLAY:
        p3_game_build_render_list(&shell->game, out);
        break;
    case P3_SHELL_PAUSE:
        p3_game_build_render_list(&shell->game, out);
        p3_render_push_rect(out, 72, 60, 176, 128, 0x0000u);
        p3_render_push_text(out, 112, 68, "PAUSED", 0x7FFFu);
        p3_render_push_text(out, 88, 84, "START RESUME", 0x7FFFu);
        p3_render_push_text(out, 88, 100, "CROSS RESTART", 0x7FFFu);
        p3_render_push_text(out, 88, 116, "TRIANGLE OPTIONS", 0x7FFFu);
        p3_render_push_text(out, 88, 132, "SQUARE SAVE", 0x7FFFu);
        p3_render_push_text(out, 88, 148, "CIRCLE TITLE", 0x7FFFu);
        if (shell->pause_save_attempted != 0u) {
            char row[32];
            snprintf(row, sizeof(row), "SAVE %s", p3_storage_status_name(shell->storage_status));
            p3_render_push_text(out, 88, 164, row, 0x4210u);
        }
        break;
    }

    base_command_count = out->count;
    push_debug_overlay(shell, out, base_command_count);
}
