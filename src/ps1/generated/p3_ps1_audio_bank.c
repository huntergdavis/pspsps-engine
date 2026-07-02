#include "p3_ps1_audio_bank.h"

typedef char P3Ps1AudioBankSlotCountCheck[
    (P3_PS1_AUDIO_BANK_SLOT_COUNT == P3_AUDIO_SFX_SLOT_COUNT) ? 1 : -1
];

const uint32_t p3_ps1_audio_sample_ui_move[16] = {
    0x2222000Cu, 0x22222222u, 0x22222222u, 0x22222222u, 0x7777000Cu, 0x77777777u, 0x77777777u, 0x77777777u,
    0x8888000Cu, 0x88888888u, 0x88888888u, 0x88888888u, 0x00000700u, 0x00000000u, 0x00000000u, 0x00000000u,
};

const uint32_t p3_ps1_audio_sample_ui_confirm[16] = {
    0x3333000Cu, 0x33333333u, 0x33333333u, 0x33333333u, 0x5555000Cu, 0x55555555u, 0x55555555u, 0x55555555u,
    0xAAAA000Cu, 0xAAAAAAAAu, 0xAAAAAAAAu, 0xAAAAAAAAu, 0x00000700u, 0x00000000u, 0x00000000u, 0x00000000u,
};

const uint32_t p3_ps1_audio_sample_ui_back[16] = {
    0x1111000Du, 0x11111111u, 0x11111111u, 0x11111111u, 0x6666000Du, 0x66666666u, 0x66666666u, 0x66666666u,
    0x9999000Du, 0x99999999u, 0x99999999u, 0x99999999u, 0x00000700u, 0x00000000u, 0x00000000u, 0x00000000u,
};

const uint32_t p3_ps1_audio_sample_jump[16] = {
    0x3333000Cu, 0x33333333u, 0x33333333u, 0x33333333u, 0x5555000Cu, 0x55555555u, 0x55555555u, 0x55555555u,
    0xAAAA000Cu, 0xAAAAAAAAu, 0xAAAAAAAAu, 0xAAAAAAAAu, 0x00000700u, 0x00000000u, 0x00000000u, 0x00000000u,
};

const uint32_t p3_ps1_audio_sample_pickup[16] = {
    0x2222000Cu, 0x22222222u, 0x22222222u, 0x22222222u, 0x7777000Cu, 0x77777777u, 0x77777777u, 0x77777777u,
    0x8888000Cu, 0x88888888u, 0x88888888u, 0x88888888u, 0x00000700u, 0x00000000u, 0x00000000u, 0x00000000u,
};

const uint32_t p3_ps1_audio_sample_stomp[16] = {
    0x1111000Eu, 0x11111111u, 0x11111111u, 0x11111111u, 0x4444000Eu, 0x44444444u, 0x44444444u, 0x44444444u,
    0xCCCC000Eu, 0xCCCCCCCCu, 0xCCCCCCCCu, 0xCCCCCCCCu, 0x00000700u, 0x00000000u, 0x00000000u, 0x00000000u,
};

const uint32_t p3_ps1_audio_sample_respawn[16] = {
    0x1111000Eu, 0x11111111u, 0x11111111u, 0x11111111u, 0x4444000Eu, 0x44444444u, 0x44444444u, 0x44444444u,
    0xCCCC000Eu, 0xCCCCCCCCu, 0xCCCCCCCCu, 0xCCCCCCCCu, 0x00000700u, 0x00000000u, 0x00000000u, 0x00000000u,
};

const uint32_t p3_ps1_audio_sample_goal[16] = {
    0x3333000Cu, 0x33333333u, 0x33333333u, 0x33333333u, 0x5555000Cu, 0x55555555u, 0x55555555u, 0x55555555u,
    0xAAAA000Cu, 0xAAAAAAAAu, 0xAAAAAAAAu, 0xAAAAAAAAu, 0x00000700u, 0x00000000u, 0x00000000u, 0x00000000u,
};

const P3Ps1AudioResidentSample p3_ps1_audio_resident_bank[P3_AUDIO_SFX_SLOT_COUNT] = {
    [P3_AUDIO_SFX_SLOT_UI_MOVE] = {p3_ps1_audio_sample_ui_move, "ui_move", 64u, 14000u},
    [P3_AUDIO_SFX_SLOT_UI_CONFIRM] = {p3_ps1_audio_sample_ui_confirm, "ui_confirm", 64u, 16000u},
    [P3_AUDIO_SFX_SLOT_UI_BACK] = {p3_ps1_audio_sample_ui_back, "ui_back", 64u, 9000u},
    [P3_AUDIO_SFX_SLOT_JUMP] = {p3_ps1_audio_sample_jump, "jump", 64u, 15000u},
    [P3_AUDIO_SFX_SLOT_PICKUP] = {p3_ps1_audio_sample_pickup, "pickup", 64u, 12000u},
    [P3_AUDIO_SFX_SLOT_STOMP] = {p3_ps1_audio_sample_stomp, "stomp", 64u, 8000u},
    [P3_AUDIO_SFX_SLOT_RESPAWN] = {p3_ps1_audio_sample_respawn, "respawn", 64u, 7000u},
    [P3_AUDIO_SFX_SLOT_GOAL] = {p3_ps1_audio_sample_goal, "goal", 64u, 18000u},
};
