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

int main(void)
{
    test_version_string();

    if (failures != 0) {
        fprintf(stderr, "%d test failure(s)\n", failures);
        return 1;
    }

    puts("p3_unit_tests: ok");
    return 0;
}

