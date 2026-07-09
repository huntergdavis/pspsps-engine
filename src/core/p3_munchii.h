#ifndef P3_MUNCHII_H
#define P3_MUNCHII_H

/*
 * Munchii's animation frames and beagle palette, ported from scamper-engine
 * (engine/src/munchii.rs). A 19x6 character grid per frame; the renderer draws
 * it four ways for the fidelity ladder (high-res pixel blocks, chunky 8-bit
 * blocks, colour text glyphs, b&w text glyphs). Pure data, host-testable.
 */

#include <stdint.h>

#define P3_MUNCHII_COLS 15
#define P3_MUNCHII_ROWS 6

/* Frame count for an animation ("walk", "jump", "idle"); unknown -> walk. */
uint16_t p3_munchii_frame_count(const char *anim);

/* The 19-char (+NUL) row string for (anim, frame, row). frame wraps to the
 * animation's length; row >= 6 returns "". */
const char *p3_munchii_row(const char *anim, uint16_t frame, uint16_t row);

/* Beagle palette for a glyph char: near-black nose/eyes, white muzzle/belly,
 * brown everything else. Matches scamper's beagle_rgb. */
void p3_munchii_rgb(char ch, uint8_t *r, uint8_t *g, uint8_t *b);

#endif
