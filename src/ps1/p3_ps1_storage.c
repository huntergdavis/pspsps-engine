#include "p3_ps1_storage.h"
#include "p3_ps1_spi.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <psxapi.h>
#include <psxgpu.h>

#define P3_MC_CMD_READ 0x52u
#define P3_MC_CMD_WRITE 0x57u
#define P3_MC_SECTOR_SIZE 128u
#define P3_MC_FRAME_SIZE 8192u
#define P3_MC_SECTORS_PER_BLOCK 64u
#define P3_MC_DATA_OFFSET 0x180u
#define P3_MC_DIR_FIRST_SECTOR 1u
#define P3_MC_DIR_LAST_SECTOR 15u
#define P3_MC_FILENAME "BAZOOM-00001ZOOMIES"
#define P3_MC_LEGACY_FILENAME "BASLUS-00000PSP3"
#define P3_MC_TITLE "ZOOMIES"

static volatile int card_done;
static volatile size_t card_rx_len;
static volatile uint8_t card_rx[P3_PS1_SPI_BUFF_LEN];
static uint8_t card_frame[P3_MC_FRAME_SIZE];

static void card_callback(uint32_t port, const volatile uint8_t *buffer, size_t length)
{
    (void)port;
    if (length > sizeof(card_rx)) {
        length = sizeof(card_rx);
    }
    for (size_t i = 0u; i < length; i++) {
        card_rx[i] = buffer[i];
    }
    card_rx_len = length;
    card_done = 1;
}

static int wait_done(void)
{
    for (uint32_t i = 0u; i < 600u && card_done == 0; i++) {
        VSync(0);
    }
    return card_done != 0;
}

static void set_message(P3Ps1Storage *storage, const char *message)
{
    if (storage != 0) {
        storage->last_message = message;
    }
}

static uint8_t dir_checksum(const uint8_t *entry)
{
    uint8_t checksum = 0u;
    for (uint32_t i = 0u; i < 127u; i++) {
        checksum ^= entry[i];
    }
    return checksum;
}

static int dir_entry_matches_filename(const uint8_t *entry, const char *filename, size_t filename_len)
{
    return entry[0] == 0x53u &&
           memcmp(&entry[10], filename, filename_len) == 0 &&
           dir_checksum(entry) == entry[127];
}

static int dir_entry_is_free(const uint8_t *entry)
{
    return entry[0] == 0x00u || entry[0] == 0x51u || entry[0] == 0xA0u;
}

static void write_u16(uint8_t *out, uint16_t value)
{
    out[0] = (uint8_t)(value & 0xFFu);
    out[1] = (uint8_t)((value >> 8u) & 0xFFu);
}

static uint16_t read_u16(const uint8_t *in)
{
    return (uint16_t)in[0] | (uint16_t)((uint16_t)in[1] << 8u);
}

static P3StorageStatus read_sector(uint32_t sector, uint8_t out[P3_MC_SECTOR_SIZE])
{
    P3Ps1SpiRequest *request;
    uint8_t sector_hi = (uint8_t)((sector >> 8u) & 0xFFu);
    uint8_t sector_lo = (uint8_t)(sector & 0xFFu);

    EnterCriticalSection();
    request = p3_ps1_spi_create_request();
    if (request == 0) {
        ExitCriticalSection();
        return P3_STORAGE_FAILED;
    }
    memset(request->data, 0, P3_PS1_SPI_BUFF_LEN);
    request->data[0] = 0x81u;
    request->data[1] = P3_MC_CMD_READ;
    request->data[4] = sector_hi;
    request->data[5] = sector_lo;
    request->len = 140u;
    request->port = 0u;
    request->callback = card_callback;
    card_done = 0;
    card_rx_len = 0u;
    ExitCriticalSection();

    if (!wait_done()) {
        return P3_STORAGE_NO_CARD;
    }
    if (card_rx_len < 139u || card_rx[1] != 0x5Au || card_rx[2] != 0x5Du) {
        return P3_STORAGE_NO_CARD;
    }
    if (card_rx[7] != sector_hi || card_rx[8] != sector_lo) {
        return P3_STORAGE_FAILED;
    }

    for (uint32_t i = 0u; i < P3_MC_SECTOR_SIZE; i++) {
        out[i] = card_rx[9u + i];
    }
    return P3_STORAGE_OK;
}

static P3StorageStatus write_sector(uint32_t sector, const uint8_t data[P3_MC_SECTOR_SIZE])
{
    P3Ps1SpiRequest *request;
    uint8_t checksum;

    EnterCriticalSection();
    request = p3_ps1_spi_create_request();
    if (request == 0) {
        ExitCriticalSection();
        return P3_STORAGE_FAILED;
    }
    memset(request->data, 0, P3_PS1_SPI_BUFF_LEN);
    request->data[0] = 0x81u;
    request->data[1] = P3_MC_CMD_WRITE;
    request->data[4] = (uint8_t)((sector >> 8u) & 0xFFu);
    request->data[5] = (uint8_t)(sector & 0xFFu);
    checksum = request->data[4] ^ request->data[5];
    for (uint32_t i = 0u; i < P3_MC_SECTOR_SIZE; i++) {
        request->data[6u + i] = data[i];
        checksum ^= data[i];
    }
    request->data[134] = checksum;
    request->len = 138u;
    request->port = 0u;
    request->callback = card_callback;
    card_done = 0;
    card_rx_len = 0u;
    ExitCriticalSection();

    if (!wait_done()) {
        return P3_STORAGE_NO_CARD;
    }
    if (card_rx_len < 137u || card_rx[1] != 0x5Au || card_rx[2] != 0x5Du) {
        return P3_STORAGE_NO_CARD;
    }
    if (card_rx[card_rx_len - 1u] != 0x47u) {
        return P3_STORAGE_FAILED;
    }
    return P3_STORAGE_OK;
}

static void build_dir_entry(uint8_t *entry)
{
    memset(entry, 0, P3_MC_SECTOR_SIZE);
    entry[0] = 0x53u;
    entry[4] = (uint8_t)(P3_MC_FRAME_SIZE & 0xFFu);
    entry[5] = (uint8_t)((P3_MC_FRAME_SIZE >> 8u) & 0xFFu);
    entry[8] = 0xFFu;
    entry[9] = 0xFFu;
    memcpy(&entry[10], P3_MC_FILENAME, sizeof(P3_MC_FILENAME));
    entry[127] = dir_checksum(entry);
}

static void write_sc_header(uint8_t *frame)
{
    frame[0] = 'S';
    frame[1] = 'C';
    frame[2] = 0x11u;
    frame[3] = 0x01u;
    memcpy(&frame[4], P3_MC_TITLE, sizeof(P3_MC_TITLE) - 1u);
}

static void write_icon_clut(uint8_t *frame)
{
    static const uint16_t palette[16] = {
        0x0000u, 0x0000u, 0x8210u, 0x83E0u,
        0xFC00u, 0xFFE0u, 0x801Fu, 0xFFFFu,
        0x0000u, 0x0000u, 0x0000u, 0x0000u,
        0x0000u, 0x0000u, 0x0000u, 0x0000u
    };

    for (uint32_t i = 0u; i < 16u; i++) {
        write_u16(&frame[0x80u + i * 2u], palette[i]);
    }
}

static void write_icon_bitmap(uint8_t *frame)
{
    uint8_t *icon = &frame[0x100u];

    for (uint32_t y = 0u; y < 16u; y++) {
        for (uint32_t x = 0u; x < 16u; x += 2u) {
            uint8_t left = 2u;
            uint8_t right = 2u;
            if (y == 0u || y == 15u || x == 0u || x == 14u) {
                left = 7u;
                right = 7u;
            } else if (y >= 4u && y <= 11u && x >= 4u && x <= 10u) {
                left = 5u;
                right = 5u;
            } else if ((x + y) % 5u == 0u) {
                left = 4u;
                right = 4u;
            }
            icon[y * 8u + x / 2u] = (uint8_t)(left | (uint8_t)(right << 4u));
        }
    }
}

static size_t encoded_size_from_frame(const uint8_t *data)
{
    uint16_t payload_size;
    size_t total;

    if (data[0] != 'P' || data[1] != '3' || data[2] != 'S' || data[3] != 'V') {
        return 0u;
    }
    payload_size = read_u16(&data[6]);
    total = 8u + (size_t)payload_size + 4u;
    if (total > P3_SAVE_MAX_BYTES || P3_MC_DATA_OFFSET + total > P3_MC_FRAME_SIZE) {
        return 0u;
    }
    return total;
}

static P3StorageStatus find_save_block(
    uint32_t *out_block,
    uint32_t *out_free_block,
    int *out_is_legacy
)
{
    uint8_t entry[P3_MC_SECTOR_SIZE];
    uint32_t first_free = 0u;
    uint32_t legacy_block = 0u;

    if (out_is_legacy != 0) {
        *out_is_legacy = 0;
    }

    for (uint32_t sector = P3_MC_DIR_FIRST_SECTOR; sector <= P3_MC_DIR_LAST_SECTOR; sector++) {
        P3StorageStatus status = read_sector(sector, entry);
        if (status != P3_STORAGE_OK) {
            return status;
        }
        if (dir_entry_matches_filename(entry, P3_MC_FILENAME, sizeof(P3_MC_FILENAME) - 1u)) {
            *out_block = sector;
            if (out_free_block != 0) {
                *out_free_block = first_free;
            }
            return P3_STORAGE_OK;
        }
        if (legacy_block == 0u &&
            dir_entry_matches_filename(
                entry,
                P3_MC_LEGACY_FILENAME,
                sizeof(P3_MC_LEGACY_FILENAME) - 1u
            )) {
            legacy_block = sector;
        }
        if (first_free == 0u && dir_entry_is_free(entry)) {
            first_free = sector;
        }
    }

    if (out_free_block != 0) {
        *out_free_block = first_free;
    }
    if (legacy_block != 0u) {
        *out_block = legacy_block;
        if (out_is_legacy != 0) {
            *out_is_legacy = 1;
        }
        return P3_STORAGE_OK;
    }
    return P3_STORAGE_NO_SAVE;
}

static P3StorageStatus load_save(void *user, P3SaveData *out_save)
{
    P3Ps1Storage *storage = (P3Ps1Storage *)user;
    uint32_t block = 0u;
    P3StorageStatus status;
    size_t encoded_size;
    int is_legacy = 0;

    p3_ps1_spi_set_poll_rate(50u);
    status = find_save_block(&block, 0, &is_legacy);
    if (status == P3_STORAGE_NO_SAVE) {
        p3_ps1_spi_set_poll_rate(250u);
        set_message(storage, "no save");
        return P3_STORAGE_NO_SAVE;
    }
    if (status != P3_STORAGE_OK) {
        p3_ps1_spi_set_poll_rate(250u);
        set_message(storage, "card read failed");
        return status;
    }

    for (uint32_t sector = 0u; sector < P3_MC_SECTORS_PER_BLOCK; sector++) {
        status = read_sector(block * P3_MC_SECTORS_PER_BLOCK + sector, &card_frame[sector * P3_MC_SECTOR_SIZE]);
        if (status != P3_STORAGE_OK) {
            p3_ps1_spi_set_poll_rate(250u);
            set_message(storage, "save read failed");
            return status;
        }
    }
    p3_ps1_spi_set_poll_rate(250u);

    encoded_size = encoded_size_from_frame(&card_frame[P3_MC_DATA_OFFSET]);
    if (encoded_size == 0u ||
        p3_save_decode(out_save, &card_frame[P3_MC_DATA_OFFSET], encoded_size) != P3_SAVE_OK) {
        set_message(storage, "corrupt save");
        return P3_STORAGE_CORRUPT;
    }

    set_message(storage, is_legacy ? "loaded legacy; save to migrate" : "loaded");
    return P3_STORAGE_OK;
}

static P3StorageStatus save_data(void *user, const P3SaveData *save)
{
    P3Ps1Storage *storage = (P3Ps1Storage *)user;
    uint8_t dir_entry[P3_MC_SECTOR_SIZE];
    uint32_t block = 0u;
    uint32_t free_block = 0u;
    P3StorageStatus status;
    size_t encoded_size;

    memset(card_frame, 0, sizeof(card_frame));
    write_sc_header(card_frame);
    write_icon_clut(card_frame);
    write_icon_bitmap(card_frame);

    encoded_size = p3_save_encode(save, &card_frame[P3_MC_DATA_OFFSET], P3_SAVE_MAX_BYTES);
    if (encoded_size == 0u) {
        set_message(storage, "encode failed");
        return P3_STORAGE_FAILED;
    }

    p3_ps1_spi_set_poll_rate(50u);
    status = find_save_block(&block, &free_block, 0);
    if (status == P3_STORAGE_NO_SAVE) {
        if (free_block == 0u) {
            p3_ps1_spi_set_poll_rate(250u);
            set_message(storage, "card full");
            return P3_STORAGE_FULL;
        }
        block = free_block;
    } else if (status != P3_STORAGE_OK) {
        p3_ps1_spi_set_poll_rate(250u);
        set_message(storage, "card unavailable");
        return status;
    }

    for (uint32_t sector = 0u; sector < P3_MC_SECTORS_PER_BLOCK; sector++) {
        status = write_sector(block * P3_MC_SECTORS_PER_BLOCK + sector, &card_frame[sector * P3_MC_SECTOR_SIZE]);
        if (status != P3_STORAGE_OK) {
            p3_ps1_spi_set_poll_rate(250u);
            set_message(storage, "save write failed");
            return status;
        }
    }

    build_dir_entry(dir_entry);
    status = write_sector(block, dir_entry);
    p3_ps1_spi_set_poll_rate(250u);
    if (status != P3_STORAGE_OK) {
        set_message(storage, "dir write failed");
        return status;
    }

    set_message(storage, "saved");
    return P3_STORAGE_OK;
}

void p3_ps1_storage_init(P3Ps1Storage *storage)
{
    if (storage != 0) {
        storage->last_message = "idle";
    }
}

P3Storage p3_ps1_storage_as_storage(P3Ps1Storage *storage)
{
    P3Storage out;
    out.user = storage;
    out.load = load_save;
    out.save = save_data;
    return out;
}

const char *p3_ps1_storage_last_message(const P3Ps1Storage *storage)
{
    if (storage == 0 || storage->last_message == 0) {
        return "idle";
    }
    return storage->last_message;
}
