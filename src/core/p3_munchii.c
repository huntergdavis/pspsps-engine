#include "p3_munchii.h"
#include "p3_munchii_frames.h"

#include <string.h>

uint16_t p3_munchii_frame_count(const char *anim)
{
    if (anim != 0 && strcmp(anim, "jump") == 0) {
        return P3_MUNCHII_JUMP_FRAMES;
    }
    if (anim != 0 && strcmp(anim, "idle") == 0) {
        return P3_MUNCHII_IDLE_FRAMES;
    }
    return P3_MUNCHII_WALK_FRAMES;
}

const char *p3_munchii_row(const char *anim, uint16_t frame, uint16_t row)
{
    if (row >= P3_MUNCHII_ROWS) {
        return "";
    }
    if (anim != 0 && strcmp(anim, "jump") == 0) {
        return P3_MUNCHII_JUMP[frame % P3_MUNCHII_JUMP_FRAMES][row];
    }
    if (anim != 0 && strcmp(anim, "idle") == 0) {
        return P3_MUNCHII_IDLE[frame % P3_MUNCHII_IDLE_FRAMES][row];
    }
    return P3_MUNCHII_WALK[frame % P3_MUNCHII_WALK_FRAMES][row];
}

void p3_munchii_rgb(char ch, uint8_t *r, uint8_t *g, uint8_t *b)
{
    switch (ch) {
    case '@':
    case 'o':
    case '^':
    case 'x':
    case 'X':
    case '-':
        *r = 28u; *g = 22u; *b = 18u; /* nose / eye — near-black */
        break;
    case '=':
    case '_':
        *r = 238u; *g = 230u; *b = 214u; /* muzzle / belly — white */
        break;
    default:
        *r = 156u; *g = 102u; *b = 58u; /* fur / ears / legs / tail — brown */
        break;
    }
}
