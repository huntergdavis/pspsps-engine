#ifndef P3_FIXED_H
#define P3_FIXED_H

/*
 * Deterministic fixed-point math for the pspsps runner core.
 *
 * FP = 256 (8 fractional bits): one pixel is 256 units, so sub-pixel motion has
 * ~1/256 px resolution. int32_t range covers +-8.3M px, comfortably past the
 * 64000 px course. The exact same integer ops run on host and PS1, so state
 * hashes match. All velocities are px/second in fixed-point; positions are px
 * in fixed-point; one tick is 1/60 s, so a per-tick position delta is vel/60.
 */

#include "p3_sin256.h"

#include <stdint.h>

typedef int32_t p3_fixed;

#define P3_FP_SHIFT 8
#define P3_FP_ONE (1 << P3_FP_SHIFT)   /* 256 == 1.0 */
#define P3_TICKS_PER_SEC 60

static inline p3_fixed p3_fixed_from_int(int32_t v)
{
    /* Shift through unsigned: left-shifting a negative (or overflowing) signed
     * int is undefined behavior in C, and the host golden harness may run under
     * UBSan. The unsigned shift wraps to the identical two's-complement bit
     * pattern that both the x86-64 and mipsel gcc targets already produce, so
     * determinism is preserved. */
    return (p3_fixed)((uint32_t)v << P3_FP_SHIFT);
}

/* Floor toward negative infinity: tile-index math wants tile = floor(px).
 * This relies on the right shift of a negative value being an arithmetic
 * (sign-extending) shift. That is implementation-defined in C, but every target
 * here is gcc (x86-64 host and mipsel PS1), both of which arithmetic-shift, so
 * host and PS1 agree bit-for-bit. Do not build the core with a compiler that
 * logical-shifts signed values. */
static inline int32_t p3_fixed_floor(p3_fixed v)
{
    return (int32_t)(v >> P3_FP_SHIFT);
}

static inline p3_fixed p3_fixed_mul(p3_fixed a, p3_fixed b)
{
    return (p3_fixed)(((int64_t)a * (int64_t)b) >> P3_FP_SHIFT);
}

static inline p3_fixed p3_fixed_div(p3_fixed a, p3_fixed b)
{
    if (b == 0) {
        return 0;
    }
    return (p3_fixed)(((int64_t)a << P3_FP_SHIFT) / (int64_t)b);
}

/* A per-tick delta from a per-second fixed-point rate: rate * (1/60). */
static inline p3_fixed p3_fixed_per_tick(p3_fixed per_second)
{
    return per_second / P3_TICKS_PER_SEC;
}

/* sin(2*pi*angle/256) in fixed-point, angle wrapped to 0..255. */
static inline p3_fixed p3_fixed_sin(int32_t angle)
{
    return (p3_fixed)P3_SIN256[(uint8_t)(angle & 0xFF)];
}

static inline p3_fixed p3_fixed_clamp(p3_fixed v, p3_fixed lo, p3_fixed hi)
{
    if (v < lo) {
        return lo;
    }
    if (v > hi) {
        return hi;
    }
    return v;
}

#endif
