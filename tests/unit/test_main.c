#include "p3_input.h"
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

int main(void)
{
    test_version_string();
    test_input_edges();

    if (failures != 0) {
        fprintf(stderr, "%d test failure(s)\n", failures);
        return 1;
    }

    puts("p3_unit_tests: ok");
    return 0;
}
