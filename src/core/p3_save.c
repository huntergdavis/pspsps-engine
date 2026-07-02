#include "p3_save.h"

#include <string.h>

#define P3_SAVE_HEADER_BYTES 8u
#define P3_SAVE_CRC_BYTES 4u
#define P3_SAVE_ENTRY_BYTES 12u
#define P3_SAVE_PAYLOAD_LEGACY_FIXED_BYTES 8u
#define P3_SAVE_PAYLOAD_FIXED_BYTES 16u

static uint32_t crc32_update(uint32_t crc, uint8_t byte)
{
    crc ^= byte;
    for (uint32_t i = 0u; i < 8u; i++) {
        uint32_t mask = 0u - (crc & 1u);
        crc = (crc >> 1u) ^ (0xEDB88320u & mask);
    }
    return crc;
}

static uint32_t crc32_bytes(const uint8_t *data, size_t size)
{
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0u; i < size; i++) {
        crc = crc32_update(crc, data[i]);
    }
    return crc ^ 0xFFFFFFFFu;
}

static void write_u16(uint8_t *out, uint16_t value)
{
    out[0] = (uint8_t)(value & 0xFFu);
    out[1] = (uint8_t)((value >> 8u) & 0xFFu);
}

static void write_u32(uint8_t *out, uint32_t value)
{
    out[0] = (uint8_t)(value & 0xFFu);
    out[1] = (uint8_t)((value >> 8u) & 0xFFu);
    out[2] = (uint8_t)((value >> 16u) & 0xFFu);
    out[3] = (uint8_t)((value >> 24u) & 0xFFu);
}

static uint16_t read_u16(const uint8_t *in)
{
    return (uint16_t)in[0] | (uint16_t)((uint16_t)in[1] << 8u);
}

static uint32_t read_u32(const uint8_t *in)
{
    return (uint32_t)in[0] |
           ((uint32_t)in[1] << 8u) |
           ((uint32_t)in[2] << 16u) |
           ((uint32_t)in[3] << 24u);
}

void p3_save_defaults(P3SaveData *save)
{
    memset(save, 0, sizeof(*save));
    save->settings.default_tier = 4u;
    p3_scores_init(&save->scores, P3_SCORE_HIGHER_BETTER);
}

size_t p3_save_encode(const P3SaveData *save, uint8_t *out, size_t capacity)
{
    uint32_t payload_len = P3_SAVE_PAYLOAD_FIXED_BYTES + save->scores.count * P3_SAVE_ENTRY_BYTES;
    uint32_t total = P3_SAVE_HEADER_BYTES + payload_len + P3_SAVE_CRC_BYTES;
    uint8_t *p;
    uint32_t crc;

    if (save->scores.count > P3_SCORE_CAPACITY || total > capacity || total > P3_SAVE_MAX_BYTES) {
        return 0u;
    }

    out[0] = 'P';
    out[1] = '3';
    out[2] = 'S';
    out[3] = 'V';
    write_u16(&out[4], (uint16_t)P3_SAVE_VERSION);
    write_u16(&out[6], (uint16_t)payload_len);

    p = &out[P3_SAVE_HEADER_BYTES];
    *p++ = save->settings.sound_muted ? 1u : 0u;
    *p++ = save->settings.default_tier;
    *p++ = save->settings.difficulty;
    *p++ = (uint8_t)save->scores.sort;
    *p++ = (uint8_t)save->scores.count;
    *p++ = save->settings.control_scheme;
    *p++ = save->settings.reduced_camera_motion ? 1u : 0u;
    *p++ = 0u;
    write_u16(p, save->progress.last_level_slot);
    p += 2;
    write_u16(p, save->progress.highest_unlocked_level);
    p += 2;
    write_u32(p, save->progress.completed_level_mask);
    p += 4;

    for (uint32_t i = 0u; i < save->scores.count; i++) {
        const P3ScoreEntry *entry = &save->scores.entries[i];
        write_u32(p, (uint32_t)entry->value);
        p += 4;
        write_u32(p, entry->order);
        p += 4;
        memcpy(p, entry->name, P3_SCORE_NAME_LEN + 1u);
        p += 4;
    }

    crc = crc32_bytes(out, P3_SAVE_HEADER_BYTES + payload_len);
    write_u32(&out[P3_SAVE_HEADER_BYTES + payload_len], crc);
    return total;
}

P3SaveStatus p3_save_decode(P3SaveData *save, const uint8_t *data, size_t size)
{
    uint16_t version;
    uint16_t payload_len;
    uint32_t expected_crc;
    uint32_t actual_crc;
    const uint8_t *p;
    uint8_t score_count;
    P3ScoreSort sort;
    uint8_t has_progress;

    if (size < P3_SAVE_HEADER_BYTES + P3_SAVE_PAYLOAD_FIXED_BYTES + P3_SAVE_CRC_BYTES) {
        return P3_SAVE_TOO_SMALL;
    }
    if (data[0] != 'P' || data[1] != '3' || data[2] != 'S' || data[3] != 'V') {
        return P3_SAVE_INVALID;
    }

    version = read_u16(&data[4]);
    payload_len = read_u16(&data[6]);
    if (version != P3_SAVE_VERSION) {
        return P3_SAVE_INVALID;
    }
    if ((size_t)payload_len + P3_SAVE_HEADER_BYTES + P3_SAVE_CRC_BYTES != size) {
        return P3_SAVE_INVALID;
    }
    if (payload_len < P3_SAVE_PAYLOAD_LEGACY_FIXED_BYTES) {
        return P3_SAVE_INVALID;
    }

    expected_crc = read_u32(&data[P3_SAVE_HEADER_BYTES + payload_len]);
    actual_crc = crc32_bytes(data, P3_SAVE_HEADER_BYTES + payload_len);
    if (expected_crc != actual_crc) {
        return P3_SAVE_INVALID;
    }

    p = &data[P3_SAVE_HEADER_BYTES];
    save->settings.sound_muted = *p++ ? 1u : 0u;
    save->settings.default_tier = *p++;
    save->settings.difficulty = *p++;
    sort = (P3ScoreSort)*p++;
    score_count = *p++;
    save->settings.control_scheme = *p++;
    save->settings.reduced_camera_motion = *p++ ? 1u : 0u;
    p++;
    save->progress.last_level_slot = 0u;
    save->progress.highest_unlocked_level = 0u;
    save->progress.completed_level_mask = 0u;

    if (sort != P3_SCORE_HIGHER_BETTER && sort != P3_SCORE_LOWER_BETTER) {
        return P3_SAVE_INVALID;
    }
    if (score_count > P3_SCORE_CAPACITY) {
        return P3_SAVE_INVALID;
    }
    if (payload_len == P3_SAVE_PAYLOAD_FIXED_BYTES + (uint16_t)score_count * P3_SAVE_ENTRY_BYTES) {
        has_progress = 1u;
    } else if (payload_len == P3_SAVE_PAYLOAD_LEGACY_FIXED_BYTES + (uint16_t)score_count * P3_SAVE_ENTRY_BYTES) {
        has_progress = 0u;
    } else {
        return P3_SAVE_INVALID;
    }

    if (has_progress != 0u) {
        save->progress.last_level_slot = read_u16(p);
        p += 2;
        save->progress.highest_unlocked_level = read_u16(p);
        p += 2;
        save->progress.completed_level_mask = read_u32(p);
        p += 4;
    }

    p3_scores_init(&save->scores, sort);
    save->scores.count = score_count;

    for (uint32_t i = 0u; i < score_count; i++) {
        P3ScoreEntry *entry = &save->scores.entries[i];
        entry->value = (int32_t)read_u32(p);
        p += 4;
        entry->order = read_u32(p);
        p += 4;
        memcpy(entry->name, p, P3_SCORE_NAME_LEN + 1u);
        entry->name[P3_SCORE_NAME_LEN] = '\0';
        p += 4;
        if (entry->order >= save->scores.next_order) {
            save->scores.next_order = entry->order + 1u;
        }
    }

    return P3_SAVE_OK;
}
