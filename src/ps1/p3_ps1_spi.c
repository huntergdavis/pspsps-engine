#include "p3_ps1_spi.h"

#include <stdlib.h>
#include <string.h>
#include <hwregs_c.h>
#include <psxapi.h>
#include <psxetc.h>
#include <psxpad.h>

typedef struct P3Ps1SpiContext {
    uint8_t tx[P3_PS1_SPI_BUFF_LEN];
    uint8_t rx[P3_PS1_SPI_BUFF_LEN];
    uint32_t tx_len;
    uint32_t rx_len;
    uint32_t port;
    P3Ps1SpiCallback callback;
} P3Ps1SpiContext;

static volatile P3Ps1SpiContext spi_context;
static volatile P3Ps1SpiRequest *current_request;
static volatile P3Ps1SpiCallback default_callback;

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
    spi_context.callback = default_callback;
}

static void next_request(void)
{
    P3Ps1SpiRequest *next;

    memcpy((void *)spi_context.tx, (const void *)current_request->data, current_request->len);
    spi_context.tx_len = current_request->len;
    spi_context.rx_len = 0u;
    spi_context.port = current_request->port;
    spi_context.callback = current_request->callback;

    next = current_request->next;
    free((void *)current_request);
    current_request = next;
}

static void spi_poll_irq_handler(void)
{
    if ((SIO_STAT(0) & 0x0002u) != 0u && spi_context.rx_len > 0u) {
        spi_context.rx[spi_context.rx_len - 1u] = (uint8_t)SIO_DATA(0);
    }

    if (spi_context.callback != 0) {
        spi_context.callback(spi_context.port, spi_context.rx, spi_context.rx_len);
    }

    if (current_request != 0) {
        next_request();
    } else {
        create_poll_request();
    }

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

P3Ps1SpiRequest *p3_ps1_spi_create_request(void)
{
    P3Ps1SpiRequest *request = (P3Ps1SpiRequest *)malloc(sizeof(*request));

    if (request == 0) {
        return 0;
    }
    memset(request, 0, sizeof(*request));

    if (current_request == 0) {
        current_request = request;
    } else {
        volatile P3Ps1SpiRequest *last = current_request;
        while (last->next != 0) {
            last = last->next;
        }
        last->next = request;
    }

    return request;
}

void p3_ps1_spi_set_poll_rate(uint32_t hz)
{
    TIMER_CTRL(2) = 0x0258u;
    if (hz < 65u) {
        TIMER_RELOAD(2) = 0xFFFFu;
    } else {
        TIMER_RELOAD(2) = (F_CPU / 8u) / hz;
    }
}

void p3_ps1_spi_init(P3Ps1SpiCallback callback)
{
    EnterCriticalSection();
    ChangeClearRCnt(2, 0);
    InterruptCallback(6, &spi_poll_irq_handler);
    InterruptCallback(7, &spi_ack_irq_handler);
    ExitCriticalSection();

    SIO_CTRL(0) = 0x0040u;
    SIO_MODE(0) = 0x000Du;
    SIO_BAUD(0) = 0x0088u;

    memset((void *)&spi_context, 0, sizeof(spi_context));
    current_request = 0;
    default_callback = callback;
    create_poll_request();
    p3_ps1_spi_set_poll_rate(250u);
}
