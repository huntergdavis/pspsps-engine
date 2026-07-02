#include "p3_ps1_input.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <hwregs_c.h>
#include <psxapi.h>
#include <psxetc.h>
#include <psxpad.h>

#define P3_PS1_SPI_BUFF_LEN 36u
#define P3_PS1_ANALOG_LOW 96u
#define P3_PS1_ANALOG_HIGH 160u

typedef void (*P3Ps1SpiCallback)(uint32_t port, const volatile uint8_t *buffer, size_t length);

typedef struct P3Ps1SpiContext {
    uint8_t tx[P3_PS1_SPI_BUFF_LEN];
    uint8_t rx[P3_PS1_SPI_BUFF_LEN];
    uint32_t tx_len;
    uint32_t rx_len;
    uint32_t port;
    P3Ps1SpiCallback callback;
} P3Ps1SpiContext;

static volatile P3Ps1SpiContext spi_context;
static volatile P3Ps1SpiCallback spi_default_callback;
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

static void create_poll_request(void)
{
    PadRequest *request = (PadRequest *)spi_context.tx;

    request->addr = 0x01u;
    request->cmd = PAD_CMD_READ;
    request->tap_mode = 0x00u;
    request->motor_l = 0x00u;
    request->motor_r = 0x00u;

    spi_context.tx_len = 5u;
    spi_context.rx_len = 0u;
    spi_context.port ^= 1u;
    spi_context.callback = spi_default_callback;
}

static void spi_poll_irq_handler(void)
{
    if ((SIO_STAT(0) & 0x0002u) != 0u && spi_context.rx_len > 0u) {
        spi_context.rx[spi_context.rx_len - 1u] = (uint8_t)SIO_DATA(0);
    }

    if (spi_context.callback != 0) {
        spi_context.callback(spi_context.port, spi_context.rx, spi_context.rx_len);
    }

    create_poll_request();

    SIO_CTRL(0) = 0x0010u;
    for (uint32_t i = 0u; i < 1000u; i++) {
        __asm__ volatile("");
    }

    SIO_CTRL(0) = (uint16_t)(0x1003u | (spi_context.port << 13u));
    for (uint32_t i = 0u; i < 2000u; i++) {
        __asm__ volatile("");
    }

    SIO_DATA(0) = spi_context.tx[0];
}

static void spi_ack_irq_handler(void)
{
    while ((SIO_STAT(0) & 0x0080u) != 0u) {
        __asm__ volatile("");
    }

    SIO_CTRL(0) = (uint16_t)(0x1013u | (spi_context.port << 13u));

    if (spi_context.rx_len == 0u) {
        (void)SIO_DATA(0);
    } else if (spi_context.rx_len <= P3_PS1_SPI_BUFF_LEN) {
        spi_context.rx[spi_context.rx_len - 1u] = (uint8_t)SIO_DATA(0);
    }

    spi_context.rx_len++;
    if (spi_context.rx_len < spi_context.tx_len) {
        SIO_DATA(0) = spi_context.tx[spi_context.rx_len];
    } else {
        SIO_DATA(0) = 0x00u;
    }
}

static void spi_set_poll_rate(uint32_t hz)
{
    TIMER_CTRL(2) = 0x0258u;
    if (hz < 65u) {
        TIMER_RELOAD(2) = 0xFFFFu;
    } else {
        TIMER_RELOAD(2) = (F_CPU / 8u) / hz;
    }
}

static void spi_init(P3Ps1SpiCallback callback)
{
    EnterCriticalSection();
    ChangeClearRCnt(2, 0);
    InterruptCallback(6, &spi_poll_irq_handler);
    InterruptCallback(7, &spi_ack_irq_handler);
    ExitCriticalSection();

    SIO_CTRL(0) = 0x0040u;
    SIO_MODE(0) = 0x000Du;
    SIO_BAUD(0) = 0x0088u;

    spi_context.port = 0u;
    spi_default_callback = callback;
    create_poll_request();
    spi_set_poll_rate(250u);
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
    memset((void *)&spi_context, 0, sizeof(spi_context));
    mark_pad_disconnected(0u);
    mark_pad_disconnected(1u);
    spi_init(&pad_poll_callback);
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
