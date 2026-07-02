#include "p3_shell.h"

static int state_can_idle_to_attract(P3ShellState state)
{
    return state == P3_SHELL_TITLE ||
           state == P3_SHELL_MAIN_MENU ||
           state == P3_SHELL_SAVE_LOAD ||
           state == P3_SHELL_HIGH_SCORES ||
           state == P3_SHELL_OPTIONS;
}

static void reset_idle(P3Shell *shell)
{
    shell->idle_frames = 0u;
}

static void go_title(P3Shell *shell)
{
    shell->state = P3_SHELL_TITLE;
    shell->menu_item = P3_MENU_START_GAME;
    shell->attract_frames = 0u;
    reset_idle(shell);
}

static void enter_attract(P3Shell *shell)
{
    shell->state = P3_SHELL_ATTRACT;
    shell->attract_frames = 0u;
    reset_idle(shell);
}

static void step_idle_timer(P3Shell *shell, const P3Input *input)
{
    if (!state_can_idle_to_attract(shell->state)) {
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
    shell->state = P3_SHELL_BOOT;
    shell->menu_item = P3_MENU_START_GAME;
    shell->idle_frames = 0u;
    shell->attract_frames = 0u;
    p3_game_init(&shell->game);
}

void p3_shell_step(P3Shell *shell, const P3Input *input)
{
    switch (shell->state) {
    case P3_SHELL_BOOT:
        go_title(shell);
        return;

    case P3_SHELL_TITLE:
        if ((input->pressed & (P3_BUTTON_CROSS | P3_BUTTON_START)) != 0u) {
            shell->state = P3_SHELL_MAIN_MENU;
            shell->menu_item = P3_MENU_START_GAME;
            reset_idle(shell);
            return;
        }
        break;

    case P3_SHELL_MAIN_MENU:
        if ((input->pressed & P3_BUTTON_DOWN) != 0u) {
            shell->menu_item = (P3MenuItem)((shell->menu_item + 1) % P3_MENU_COUNT);
            reset_idle(shell);
            return;
        }
        if ((input->pressed & P3_BUTTON_UP) != 0u) {
            shell->menu_item = (P3MenuItem)((shell->menu_item + P3_MENU_COUNT - 1) % P3_MENU_COUNT);
            reset_idle(shell);
            return;
        }
        if ((input->pressed & P3_BUTTON_CIRCLE) != 0u) {
            go_title(shell);
            return;
        }
        if ((input->pressed & P3_BUTTON_CROSS) != 0u) {
            switch (shell->menu_item) {
            case P3_MENU_START_GAME:
                p3_game_init(&shell->game);
                shell->state = P3_SHELL_GAMEPLAY;
                break;
            case P3_MENU_LOAD_GAME:
                shell->state = P3_SHELL_SAVE_LOAD;
                break;
            case P3_MENU_HIGH_SCORES:
                shell->state = P3_SHELL_HIGH_SCORES;
                break;
            case P3_MENU_OPTIONS:
                shell->state = P3_SHELL_OPTIONS;
                break;
            default:
                shell->state = P3_SHELL_TITLE;
                break;
            }
            reset_idle(shell);
            return;
        }
        break;

    case P3_SHELL_SAVE_LOAD:
    case P3_SHELL_HIGH_SCORES:
    case P3_SHELL_OPTIONS:
        if ((input->pressed & P3_BUTTON_CIRCLE) != 0u) {
            shell->state = P3_SHELL_MAIN_MENU;
            reset_idle(shell);
            return;
        }
        break;

    case P3_SHELL_ATTRACT:
        shell->attract_frames++;
        if (p3_input_any_pressed(input)) {
            go_title(shell);
        }
        return;

    case P3_SHELL_GAMEPLAY:
        if ((input->pressed & P3_BUTTON_START) != 0u) {
            shell->state = P3_SHELL_PAUSE;
            reset_idle(shell);
            return;
        }
        p3_game_step(&shell->game, input);
        reset_idle(shell);
        return;

    case P3_SHELL_PAUSE:
        if ((input->pressed & P3_BUTTON_START) != 0u) {
            shell->state = P3_SHELL_GAMEPLAY;
        } else if ((input->pressed & P3_BUTTON_CIRCLE) != 0u) {
            go_title(shell);
            return;
        }
        reset_idle(shell);
        return;
    }

    step_idle_timer(shell, input);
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
    case P3_SHELL_GAMEPLAY: return "gameplay";
    case P3_SHELL_PAUSE: return "pause";
    default: return "unknown";
    }
}

void p3_shell_build_render_list(const P3Shell *shell, P3RenderList *out)
{
    p3_render_list_init(out);
    p3_render_push_clear(out, 0x0000u);
    p3_render_push_text(out, 16, 16, "PSPSPS ENGINE", 0x7FFFu);

    switch (shell->state) {
    case P3_SHELL_BOOT:
        p3_render_push_text(out, 16, 48, "BOOT", 0x4210u);
        break;
    case P3_SHELL_TITLE:
        p3_render_push_text(out, 16, 96, "PRESS CROSS", 0x7FE0u);
        break;
    case P3_SHELL_MAIN_MENU:
        p3_render_push_text(out, 16, 56, shell->menu_item == P3_MENU_START_GAME ? "> START" : "  START", 0x7FFFu);
        p3_render_push_text(out, 16, 72, shell->menu_item == P3_MENU_LOAD_GAME ? "> LOAD" : "  LOAD", 0x7FFFu);
        p3_render_push_text(out, 16, 88, shell->menu_item == P3_MENU_HIGH_SCORES ? "> SCORES" : "  SCORES", 0x7FFFu);
        p3_render_push_text(out, 16, 104, shell->menu_item == P3_MENU_OPTIONS ? "> OPTIONS" : "  OPTIONS", 0x7FFFu);
        break;
    case P3_SHELL_SAVE_LOAD:
        p3_render_push_text(out, 16, 64, "SAVE / LOAD", 0x7FFFu);
        p3_render_push_text(out, 16, 88, "CIRCLE BACK", 0x4210u);
        break;
    case P3_SHELL_HIGH_SCORES:
        p3_render_push_text(out, 16, 64, "HIGH SCORES", 0x7FFFu);
        p3_render_push_text(out, 16, 88, "NO RECORDS", 0x4210u);
        break;
    case P3_SHELL_OPTIONS:
        p3_render_push_text(out, 16, 64, "OPTIONS", 0x7FFFu);
        p3_render_push_text(out, 16, 88, "TIER 4", 0x4210u);
        break;
    case P3_SHELL_ATTRACT:
        p3_render_push_text(out, 16, 64, "ATTRACT MODE", 0x7FE0u);
        p3_render_push_sprite(out, 128, 128, "munchii", 0u);
        break;
    case P3_SHELL_GAMEPLAY:
        p3_game_build_render_list(&shell->game, out);
        break;
    case P3_SHELL_PAUSE:
        p3_game_build_render_list(&shell->game, out);
        p3_render_push_rect(out, 92, 96, 136, 40, 0x0000u);
        p3_render_push_text(out, 112, 112, "PAUSED", 0x7FFFu);
        break;
    }
}
