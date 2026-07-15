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

typedef struct P3AudioSfxMap {
    const char *id;
    uint8_t slot;
} P3AudioSfxMap;

static const P3AudioSfxMap sfx_map[] = {
    {P3_AUDIO_SFX_UI_MOVE, P3_AUDIO_SFX_SLOT_UI_MOVE},
    {P3_AUDIO_SFX_UI_CONFIRM, P3_AUDIO_SFX_SLOT_UI_CONFIRM},
    {P3_AUDIO_SFX_UI_BACK, P3_AUDIO_SFX_SLOT_UI_BACK},
    {P3_AUDIO_SFX_JUMP, P3_AUDIO_SFX_SLOT_JUMP},
    {P3_AUDIO_SFX_PICKUP, P3_AUDIO_SFX_SLOT_PICKUP},
    {P3_AUDIO_SFX_STOMP, P3_AUDIO_SFX_SLOT_STOMP},
    {P3_AUDIO_SFX_RESPAWN, P3_AUDIO_SFX_SLOT_RESPAWN},
    {P3_AUDIO_SFX_GOAL, P3_AUDIO_SFX_SLOT_GOAL},
    {P3_AUDIO_SFX_OOPS_1950S, P3_AUDIO_SFX_SLOT_OOPS_1950S},
    {P3_AUDIO_SFX_OOPS_1980S, P3_AUDIO_SFX_SLOT_OOPS_1980S},
    {P3_AUDIO_SFX_OOPS_2000S, P3_AUDIO_SFX_SLOT_OOPS_2000S},
    {P3_AUDIO_SFX_OOPS_MODERN, P3_AUDIO_SFX_SLOT_OOPS_MODERN},
    {P3_AUDIO_SFX_GOOD_BOY_1950S, P3_AUDIO_SFX_SLOT_GOOD_BOY_1950S},
    {P3_AUDIO_SFX_GOOD_BOY_1980S, P3_AUDIO_SFX_SLOT_GOOD_BOY_1980S},
    {P3_AUDIO_SFX_GOOD_BOY_2000S, P3_AUDIO_SFX_SLOT_GOOD_BOY_2000S},
    {P3_AUDIO_SFX_GOOD_BOY_MODERN, P3_AUDIO_SFX_SLOT_GOOD_BOY_MODERN},
};

uint8_t p3_audio_sfx_slot_for_id(const char *id)
{
    if (id == 0) {
        return P3_AUDIO_SFX_SLOT_INVALID;
    }

    for (uint32_t i = 0u; i < (uint32_t)(sizeof(sfx_map) / sizeof(sfx_map[0])); i++) {
        if (strcmp(id, sfx_map[i].id) == 0) {
            return sfx_map[i].slot;
        }
    }
    return P3_AUDIO_SFX_SLOT_INVALID;
}

const char *p3_audio_sfx_id_for_slot(uint8_t slot)
{
    for (uint32_t i = 0u; i < (uint32_t)(sizeof(sfx_map) / sizeof(sfx_map[0])); i++) {
        if (slot == sfx_map[i].slot) {
            return sfx_map[i].id;
        }
    }
    return 0;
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
