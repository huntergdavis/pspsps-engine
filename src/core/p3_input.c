#include "p3_input.h"

void p3_input_update(P3Input *input, uint32_t new_held)
{
    uint32_t old_held = input->held;
    input->held = new_held;
    input->pressed = new_held & ~old_held;
    input->released = old_held & ~new_held;
}

int p3_input_any_pressed(const P3Input *input)
{
    return input->pressed != 0u;
}

int p3_input_any_active(const P3Input *input)
{
    return (input->held | input->pressed | input->released) != 0u;
}

