#include "p3_input.h"
#include "p3_shell.h"
#include "p3_version.h"

#include <stdio.h>
#include <string.h>

static int failures = 0;

#define EXPECT_TRUE(expr) do { \
    if (!(expr)) { \
        fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #expr); \
        failures++; \
    } \
} while (0)

static void test_version_string(void)
{
    EXPECT_TRUE(strcmp(p3_version_string(), "0.1.0") == 0);
}

static void test_input_edges(void)
{
    P3Input input = {0u, 0u, 0u};

    p3_input_update(&input, P3_BUTTON_CROSS | P3_BUTTON_RIGHT);
    EXPECT_TRUE(input.held == (P3_BUTTON_CROSS | P3_BUTTON_RIGHT));
    EXPECT_TRUE(input.pressed == (P3_BUTTON_CROSS | P3_BUTTON_RIGHT));
    EXPECT_TRUE(input.released == 0u);
    EXPECT_TRUE(p3_input_any_pressed(&input));
    EXPECT_TRUE(p3_input_any_active(&input));

    p3_input_update(&input, P3_BUTTON_RIGHT);
    EXPECT_TRUE(input.held == P3_BUTTON_RIGHT);
    EXPECT_TRUE(input.pressed == 0u);
    EXPECT_TRUE(input.released == P3_BUTTON_CROSS);

    p3_input_update(&input, 0u);
    EXPECT_TRUE(input.held == 0u);
    EXPECT_TRUE(input.pressed == 0u);
    EXPECT_TRUE(input.released == P3_BUTTON_RIGHT);

    p3_input_update(&input, 0u);
    EXPECT_TRUE(!p3_input_any_pressed(&input));
    EXPECT_TRUE(!p3_input_any_active(&input));
}

static P3Input *input_frame(P3Input *input, uint32_t held)
{
    p3_input_update(input, held);
    return input;
}

static void test_shell_title_menu_gameplay_pause(void)
{
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};

    p3_shell_init(&shell);
    EXPECT_TRUE(shell.state == P3_SHELL_BOOT);

    p3_shell_step(&shell, input_frame(&input, 0u));
    EXPECT_TRUE(shell.state == P3_SHELL_TITLE);
    EXPECT_TRUE(strcmp(p3_shell_state_name(shell.state), "title") == 0);

    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    EXPECT_TRUE(shell.state == P3_SHELL_MAIN_MENU);
    EXPECT_TRUE(shell.menu_item == P3_MENU_START_GAME);

    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    EXPECT_TRUE(shell.state == P3_SHELL_GAMEPLAY);

    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_START));
    EXPECT_TRUE(shell.state == P3_SHELL_PAUSE);

    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CIRCLE));
    EXPECT_TRUE(shell.state == P3_SHELL_GAMEPLAY);
}

static void test_shell_menu_routes(void)
{
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};

    p3_shell_init(&shell);
    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    p3_shell_step(&shell, input_frame(&input, 0u));

    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_DOWN));
    EXPECT_TRUE(shell.menu_item == P3_MENU_LOAD_GAME);
    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    EXPECT_TRUE(shell.state == P3_SHELL_SAVE_LOAD);

    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CIRCLE));
    EXPECT_TRUE(shell.state == P3_SHELL_MAIN_MENU);

    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_DOWN));
    EXPECT_TRUE(shell.menu_item == P3_MENU_HIGH_SCORES);
    p3_shell_step(&shell, input_frame(&input, 0u));
    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_CROSS));
    EXPECT_TRUE(shell.state == P3_SHELL_HIGH_SCORES);
}

static void test_shell_attract_timeout_and_exit(void)
{
    P3Shell shell;
    P3Input input = {0u, 0u, 0u};

    p3_shell_init(&shell);
    p3_shell_step(&shell, input_frame(&input, 0u));
    EXPECT_TRUE(shell.state == P3_SHELL_TITLE);

    for (uint32_t i = 0; i < P3_SHELL_ATTRACT_IDLE_FRAMES; i++) {
        p3_shell_step(&shell, input_frame(&input, 0u));
    }
    EXPECT_TRUE(shell.state == P3_SHELL_ATTRACT);

    p3_shell_step(&shell, input_frame(&input, P3_BUTTON_SELECT));
    EXPECT_TRUE(shell.state == P3_SHELL_TITLE);
    EXPECT_TRUE(shell.idle_frames == 0u);
    EXPECT_TRUE(shell.attract_frames == 0u);
}

int main(void)
{
    test_version_string();
    test_input_edges();
    test_shell_title_menu_gameplay_pause();
    test_shell_menu_routes();
    test_shell_attract_timeout_and_exit();

    if (failures != 0) {
        fprintf(stderr, "%d test failure(s)\n", failures);
        return 1;
    }

    puts("p3_unit_tests: ok");
    return 0;
}
