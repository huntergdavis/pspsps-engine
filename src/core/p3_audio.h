#ifndef P3_AUDIO_H
#define P3_AUDIO_H

#include <stdint.h>

#define P3_AUDIO_CAPACITY 32u
#define P3_AUDIO_ID_LEN 31u
#define P3_AUDIO_VOLUME_MAX 255u
#define P3_AUDIO_SFX_GOAL "goal"
#define P3_AUDIO_SFX_GOOD_BOY_1950S "good_boy_1950s"
#define P3_AUDIO_SFX_GOOD_BOY_1980S "good_boy_1980s"
#define P3_AUDIO_SFX_GOOD_BOY_2000S "good_boy_2000s"
#define P3_AUDIO_SFX_GOOD_BOY_MODERN "good_boy_modern"
#define P3_AUDIO_SFX_JUMP "jump"
#define P3_AUDIO_SFX_OOPS_1950S "oops_1950s"
#define P3_AUDIO_SFX_OOPS_1980S "oops_1980s"
#define P3_AUDIO_SFX_OOPS_2000S "oops_2000s"
#define P3_AUDIO_SFX_OOPS_MODERN "oops_modern"
#define P3_AUDIO_SFX_PICKUP "pickup"
#define P3_AUDIO_SFX_RESPAWN "respawn"
#define P3_AUDIO_SFX_STOMP "stomp"
#define P3_AUDIO_SFX_UI_BACK "ui_back"
#define P3_AUDIO_SFX_UI_CONFIRM "ui_confirm"
#define P3_AUDIO_SFX_UI_MOVE "ui_move"
#define P3_AUDIO_SFX_SLOT_INVALID 255u

typedef enum P3AudioSfxSlot {
    P3_AUDIO_SFX_SLOT_UI_MOVE = 0,
    P3_AUDIO_SFX_SLOT_UI_CONFIRM,
    P3_AUDIO_SFX_SLOT_UI_BACK,
    P3_AUDIO_SFX_SLOT_JUMP,
    P3_AUDIO_SFX_SLOT_PICKUP,
    P3_AUDIO_SFX_SLOT_STOMP,
    P3_AUDIO_SFX_SLOT_RESPAWN,
    P3_AUDIO_SFX_SLOT_GOAL,
    P3_AUDIO_SFX_SLOT_OOPS_1950S,
    P3_AUDIO_SFX_SLOT_OOPS_1980S,
    P3_AUDIO_SFX_SLOT_OOPS_2000S,
    P3_AUDIO_SFX_SLOT_OOPS_MODERN,
    P3_AUDIO_SFX_SLOT_GOOD_BOY_1950S,
    P3_AUDIO_SFX_SLOT_GOOD_BOY_1980S,
    P3_AUDIO_SFX_SLOT_GOOD_BOY_2000S,
    P3_AUDIO_SFX_SLOT_GOOD_BOY_MODERN,
    P3_AUDIO_SFX_SLOT_COUNT
} P3AudioSfxSlot;

typedef enum P3AudioEventType {
    P3_AUDIO_SFX = 0
} P3AudioEventType;

typedef struct P3AudioEvent {
    P3AudioEventType type;
    uint8_t volume;
    int8_t pan;
    char id[P3_AUDIO_ID_LEN + 1u];
} P3AudioEvent;

typedef struct P3AudioList {
    uint32_t count;
    uint32_t overflowed;
    P3AudioEvent events[P3_AUDIO_CAPACITY];
} P3AudioList;

void p3_audio_list_init(P3AudioList *list);
int p3_audio_push_sfx(P3AudioList *list, const char *id, uint8_t volume, int8_t pan);
uint8_t p3_audio_sfx_slot_for_id(const char *id);
const char *p3_audio_sfx_id_for_slot(uint8_t slot);
uint32_t p3_audio_list_hash(const P3AudioList *list);

#endif
