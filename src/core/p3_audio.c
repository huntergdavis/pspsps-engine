#include "p3_audio.h"

#include <string.h>

static void copy_id(char *dst, const char *src)
{
    size_t len;

    if (src == 0) {
        src = "";
    }
    len = strlen(src);
    if (len > P3_AUDIO_ID_LEN) {
        len = P3_AUDIO_ID_LEN;
    }
    memcpy(dst, src, len);
    dst[len] = '\0';
}

static uint32_t hash_byte(uint32_t hash, uint8_t byte)
{
    hash ^= byte;
    hash *= 16777619u;
    return hash;
}

static uint32_t hash_u32(uint32_t hash, uint32_t value)
{
    hash = hash_byte(hash, (uint8_t)(value & 0xFFu));
    hash = hash_byte(hash, (uint8_t)((value >> 8u) & 0xFFu));
    hash = hash_byte(hash, (uint8_t)((value >> 16u) & 0xFFu));
    hash = hash_byte(hash, (uint8_t)((value >> 24u) & 0xFFu));
    return hash;
}

void p3_audio_list_init(P3AudioList *list)
{
    if (list == 0) {
        return;
    }
    memset(list, 0, sizeof(*list));
}

int p3_audio_push_sfx(P3AudioList *list, const char *id, uint8_t volume, int8_t pan)
{
    P3AudioEvent *event;

    if (list == 0) {
        return 0;
    }
    if (list->count >= P3_AUDIO_CAPACITY) {
        list->overflowed = 1u;
        return 0;
    }

    event = &list->events[list->count++];
    event->type = P3_AUDIO_SFX;
    event->volume = volume;
    event->pan = pan;
    copy_id(event->id, id);
    return 1;
}

uint32_t p3_audio_list_hash(const P3AudioList *list)
{
    uint32_t hash = 2166136261u;

    if (list == 0) {
        return hash;
    }

    hash = hash_u32(hash, list->count);
    hash = hash_u32(hash, list->overflowed);
    for (uint32_t i = 0u; i < list->count; i++) {
        const P3AudioEvent *event = &list->events[i];
        const char *id = event->id;

        hash = hash_u32(hash, (uint32_t)event->type);
        hash = hash_byte(hash, event->volume);
        hash = hash_byte(hash, (uint8_t)event->pan);
        while (*id != '\0') {
            hash = hash_byte(hash, (uint8_t)*id);
            id++;
        }
        hash = hash_byte(hash, 0u);
    }
    return hash;
}
