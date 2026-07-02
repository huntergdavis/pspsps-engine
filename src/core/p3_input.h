#ifndef P3_INPUT_H
#define P3_INPUT_H

#include <stdint.h>

typedef enum P3Button {
    P3_BUTTON_UP = 1u << 0,
    P3_BUTTON_DOWN = 1u << 1,
    P3_BUTTON_LEFT = 1u << 2,
    P3_BUTTON_RIGHT = 1u << 3,
    P3_BUTTON_CROSS = 1u << 4,
    P3_BUTTON_CIRCLE = 1u << 5,
    P3_BUTTON_SQUARE = 1u << 6,
    P3_BUTTON_TRIANGLE = 1u << 7,
    P3_BUTTON_L1 = 1u << 8,
    P3_BUTTON_R1 = 1u << 9,
    P3_BUTTON_L2 = 1u << 10,
    P3_BUTTON_R2 = 1u << 11,
    P3_BUTTON_START = 1u << 12,
    P3_BUTTON_SELECT = 1u << 13
} P3Button;

typedef struct P3Input {
    uint32_t held;
    uint32_t pressed;
    uint32_t released;
} P3Input;

void p3_input_update(P3Input *input, uint32_t new_held);
int p3_input_any_pressed(const P3Input *input);
int p3_input_any_active(const P3Input *input);

#endif

