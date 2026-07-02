#ifndef P3_SHELL_H
#define P3_SHELL_H

#include "p3_game.h"
#include "p3_input.h"
#include "p3_render.h"
#include "p3_save.h"
#include "p3_storage.h"

#include <stdint.h>

#define P3_SHELL_FPS 60u
#define P3_SHELL_ATTRACT_IDLE_FRAMES (30u * P3_SHELL_FPS)
#define P3_SHELL_ATTRACT_LOOP_FRAMES (20u * P3_SHELL_FPS)

typedef enum P3ShellState {
    P3_SHELL_BOOT = 0,
    P3_SHELL_TITLE,
    P3_SHELL_MAIN_MENU,
    P3_SHELL_SAVE_LOAD,
    P3_SHELL_HIGH_SCORES,
    P3_SHELL_OPTIONS,
    P3_SHELL_ATTRACT,
    P3_SHELL_NAME_ENTRY,
    P3_SHELL_RUN_COMPLETE,
    P3_SHELL_GAMEPLAY,
    P3_SHELL_PAUSE
} P3ShellState;

typedef enum P3MenuItem {
    P3_MENU_START_GAME = 0,
    P3_MENU_CONTINUE_GAME,
    P3_MENU_LOAD_GAME,
    P3_MENU_HIGH_SCORES,
    P3_MENU_OPTIONS,
    P3_MENU_COUNT
} P3MenuItem;

typedef enum P3SaveMenuItem {
    P3_SAVE_MENU_SAVE = 0,
    P3_SAVE_MENU_LOAD,
    P3_SAVE_MENU_RETRY,
    P3_SAVE_MENU_CONTINUE,
    P3_SAVE_MENU_COUNT
} P3SaveMenuItem;

typedef enum P3OptionsMenuItem {
    P3_OPTIONS_MENU_FIDELITY = 0,
    P3_OPTIONS_MENU_SOUND,
    P3_OPTIONS_MENU_CONTROLS,
    P3_OPTIONS_MENU_CAMERA,
    P3_OPTIONS_MENU_DIFFICULTY,
    P3_OPTIONS_MENU_COUNT
} P3OptionsMenuItem;

typedef struct P3DebugStats {
    uint32_t memory_high_water_bytes;
    uint16_t vram_pages_used;
    uint16_t last_fatal_code;
} P3DebugStats;

typedef struct P3Shell {
    P3ShellState state;
    P3MenuItem menu_item;
    P3SaveMenuItem save_menu_item;
    P3SaveMenuItem save_retry_menu_item;
    P3OptionsMenuItem options_menu_item;
    P3ShellState options_return_state;
    uint8_t debug_overlay_enabled;
    uint32_t idle_frames;
    uint32_t attract_frames;
    uint8_t boot_status_visible;
    int32_t completed_score;
    uint32_t completed_frame;
    uint8_t completed_ranked;
    uint32_t completed_rank;
    uint8_t completion_save_attempted;
    uint8_t pause_save_attempted;
    char name_entry[P3_SCORE_NAME_LEN + 1u];
    uint8_t name_entry_cursor;
    P3Game game;
    P3AudioList audio;
    const P3Level *level;
    P3SaveData save;
    P3Storage *storage;
    P3StorageStatus storage_status;
    P3DebugStats debug_stats;
} P3Shell;

void p3_shell_init(P3Shell *shell);
void p3_shell_init_with_storage(P3Shell *shell, P3Storage *storage);
void p3_shell_set_level(P3Shell *shell, const P3Level *level);
void p3_shell_set_debug_stats(P3Shell *shell, const P3DebugStats *stats);
void p3_shell_step(P3Shell *shell, const P3Input *input);
void p3_shell_build_render_list(const P3Shell *shell, P3RenderList *out);
void p3_shell_build_audio_list(const P3Shell *shell, P3AudioList *out);
const char *p3_shell_state_name(P3ShellState state);
P3StorageStatus p3_shell_last_storage_status(const P3Shell *shell);

#endif
