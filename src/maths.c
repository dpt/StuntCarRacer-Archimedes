/*
 * Fixed-point maths, translated from the 68000 routines named below.
 *
 * ARM2 has no 16-bit load, so the tables are held as 32-bit values.
 */
#include "maths.h"

#define SINE_OFFSET       0x0e342
#define ANGLE_OFFSET      0x0e546   /* labelled reciprocalTable in the source */
#define MAGNITUDE_OFFSET  0x0f546   /* labelled arctanTable in the source */

static uint32_t sine_table[258];
static uint32_t angle_table[2048];
static uint32_t magnitude_table[2048];

static void widen(uint32_t *to, const uint8_t *from, int n)
{
    for (; n > 0; n--, from += 2) *to++ = from[0] << 8 | from[1];
}

void maths_init(const uint8_t *game_data)
{
    widen(sine_table, game_data + SINE_OFFSET, 258);
    widen(angle_table, game_data + ANGLE_OFFSET, 2048);
    widen(magnitude_table, game_data + MAGNITUDE_OFFSET, 2048);
}

/* calculateSine (phase 0) and calculateCosine (phase $4000). */
static int wave(int angle, int phase)
{
    const uint32_t *entry;
    uint32_t        a, value;

    a = angle & 0x3fff;
    if ((angle & 0x4000) == phase) a = 0x4000 - a;
    entry = sine_table + (a >> 6);
    value = ((entry[0] - entry[1]) & 0xffff) * ((a & 63) << 10) >> 16;
    value = ((entry[0] - value) & 0xffff) >> 1;
    angle ^= (angle & phase) << 1;
    return angle & 0x8000 ? -(int) value : (int) value;
}

int sine(int angle)
{
    return wave(angle, 0);
}

int cosine(int angle)
{
    return wave(angle, 0x4000);
}

/* DIVU of n << 16; on overflow the 68000 leaves the low word, which is 0. */
static uint32_t divide(uint32_t n, uint32_t d)
{
    return n >= d ? 0 : (n << 16) / d;
}

/* calculateDivision: x in D0, y in D3; the result is in D0 and D7. */
polar angle_of(int x, int y)
{
    polar out;
    int   ax, ay, angle;

    ax = (int16_t) (x < 0 ? -x : x);
    ay = (int16_t) (y < 0 ? -y : y);
    if (ay < ax) {
        out.ratio = divide(ay, ax);
        angle = angle_table[out.ratio >> 5];
        if ((x ^ y) >= 0) angle = -angle;
        angle += x < 0 ? 0xc000 : 0x4000;
    } else {
        if (ax == ay) {
            out.ratio = 0xffff;
            angle = 0x2000;
        } else {
            out.ratio = divide(ax & 0xffff, ay & 0xffff);
            angle = angle_table[out.ratio >> 5];
        }
        if ((x ^ y) < 0) angle = -angle;
        if (y < 0) angle += 0x8000;
    }
    out.angle = (int16_t) angle;
    return out;
}

/* calculateVectorMagnitude: x in D4, y in D5, ratio in D7. */
int magnitude(int x, int y, unsigned ratio)
{
    int small, large, swap;

    small = (int16_t) (x < 0 ? -x : x);
    large = (int16_t) (y < 0 ? -y : y);
    if (large < small) {
        swap = small;
        small = large;
        large = swap;
    }
    return (int16_t) ((magnitude_table[ratio >> 5] * (small & 0xffff) >> 16) + large);
}

/* generateRandomNumber */
int next_random(random_state *state)
{
    int out;

    out = (state->high & 0xffff) >> 4;
    out ^= state->high >> 17 & 0xff;
    state->high = state->high << 8 | state->low;
    state->low = out;
    return out;
}
