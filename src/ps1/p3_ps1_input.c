#include "p3_ps1_input.h"
#include "p3_ps1_spi.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <psxpad.h>

#define P3_PS1_ANALOG_LOW 96u
#define P3_PS1_ANALOG_HIGH 160u

static volatile uint8_t pad_buffer[2][34];

static void mark_pad_disconnected(uint32_t port)
{
    if (port > 1u) {
        return;
    }

    pad_buffer[port][0] = 0xFFu;
    pad_buffer[port][1] = 0x00u;
    pad_buffer[port][2] = 0xFFu;
    pad_buffer[port][3] = 0xFFu;
    for (uint32_t i = 4u; i < 34u; i++) {
        pad_buffer[port][i] = 0x00u;
    }
}

static void pad_poll_callback(uint32_t port, const volatile uint8_t *buffer, size_t length)
{
    size_t extra;

    if (port > 1u) {
        return;
    }

    if (length < 4u) {
        mark_pad_disconnected(port);
        return;
    }

    pad_buffer[port][0] = 0x00u;
    pad_buffer[port][1] = buffer[0];
    pad_buffer[port][2] = buffer[2];
    pad_buffer[port][3] = buffer[3];

    extra = length - 4u;
    if (extra > 30u) {
        extra = 30u;
    }
    for (size_t i = 0u; i < extra; i++) {
        pad_buffer[port][4u + i] = buffer[4u + i];
    }
}

static uint16_t buttons_with_analog(const volatile PADTYPE *pad)
{
    uint16_t buttons;

    if (pad == 0) {
        return 0u;
    }

    buttons = (uint16_t)(~pad->btn);
    if (pad->type == PAD_ID_ANALOG || pad->type == PAD_ID_ANALOG_STICK) {
        if (pad->ls_x < P3_PS1_ANALOG_LOW) {
            buttons |= PAD_LEFT;
        } else if (pad->ls_x > P3_PS1_ANALOG_HIGH) {
            buttons |= PAD_RIGHT;
        }

        if (pad->ls_y < P3_PS1_ANALOG_LOW) {
            buttons |= PAD_UP;
        } else if (pad->ls_y > P3_PS1_ANALOG_HIGH) {
            buttons |= PAD_DOWN;
        }
    }

    return buttons;
}

static uint32_t map_buttons(uint16_t buttons)
{
    uint32_t mapped = 0u;

    if ((buttons & PAD_UP) != 0u) mapped |= P3_BUTTON_UP;
    if ((buttons & PAD_DOWN) != 0u) mapped |= P3_BUTTON_DOWN;
    if ((buttons & PAD_LEFT) != 0u) mapped |= P3_BUTTON_LEFT;
    if ((buttons & PAD_RIGHT) != 0u) mapped |= P3_BUTTON_RIGHT;
    if ((buttons & PAD_CROSS) != 0u) mapped |= P3_BUTTON_CROSS;
    if ((buttons & PAD_CIRCLE) != 0u) mapped |= P3_BUTTON_CIRCLE;
    if ((buttons & PAD_SQUARE) != 0u) mapped |= P3_BUTTON_SQUARE;
    if ((buttons & PAD_TRIANGLE) != 0u) mapped |= P3_BUTTON_TRIANGLE;
    if ((buttons & PAD_L1) != 0u) mapped |= P3_BUTTON_L1;
    if ((buttons & PAD_R1) != 0u) mapped |= P3_BUTTON_R1;
    if ((buttons & PAD_L2) != 0u) mapped |= P3_BUTTON_L2;
    if ((buttons & PAD_R2) != 0u) mapped |= P3_BUTTON_R2;
    if ((buttons & PAD_START) != 0u) mapped |= P3_BUTTON_START;
    if ((buttons & PAD_SELECT) != 0u) mapped |= P3_BUTTON_SELECT;

    return mapped;
}

void p3_ps1_input_init(void)
{
    mark_pad_disconnected(0u);
    mark_pad_disconnected(1u);
    p3_ps1_spi_init(&pad_poll_callback);
}

void p3_ps1_input_read(P3Input *input)
{
    const volatile PADTYPE *pad = (const volatile PADTYPE *)pad_buffer[0];
    uint32_t held = 0u;

    if (
        pad->stat == 0u &&
        (pad->type == PAD_ID_DIGITAL ||
         pad->type == PAD_ID_ANALOG ||
         pad->type == PAD_ID_ANALOG_STICK)
    ) {
        held = map_buttons(buttons_with_analog(pad));
    }

    p3_input_update(input, held);
}
