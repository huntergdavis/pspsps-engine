#ifndef P3_PS1_SPI_H
#define P3_PS1_SPI_H

#include <stddef.h>
#include <stdint.h>

#define P3_PS1_SPI_BUFF_LEN 140u

typedef void (*P3Ps1SpiCallback)(uint32_t port, const volatile uint8_t *buffer, size_t length);

typedef struct P3Ps1SpiRequest {
    uint8_t data[P3_PS1_SPI_BUFF_LEN];
    uint32_t len;
    uint32_t port;
    P3Ps1SpiCallback callback;
    struct P3Ps1SpiRequest *next;
} P3Ps1SpiRequest;

P3Ps1SpiRequest *p3_ps1_spi_create_request(void);
void p3_ps1_spi_set_poll_rate(uint32_t hz);
void p3_ps1_spi_init(P3Ps1SpiCallback callback);

#endif
