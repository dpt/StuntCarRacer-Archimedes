/**
 * Maths.c
 *
 * This file is part of "Stunt Car Racer in C".
 *
 * This project recreates the Commodore Amiga version of the racing game
 * "Stunt Car Racer" in portable C code. It is free software provided without
 * warranty in the interests of education and software preservation.
 *
 * The original game and design is copyright (c) 1989 Geoff Crammond.
 * The recreated version is copyright (c) 2026-2027 David Thomas.
 */

/* Notes
 *
 * Fixed-point maths: sines, angles, magnitudes and random numbers.
 *
 * Angles are 16 bits for a whole turn, so $4000 is a quarter turn. ARM2 has no
 * 16-bit load, so the tables are held as 32-bit values.
 */

#include "StuntCarRacer/Engine/Maths.h"

/* ----------------------------------------------------------------------- */

#define SINE_OFFSET      0x0e342
#define ANGLE_OFFSET     0x0e546 /* labelled reciprocalTable in the source */
#define MAGNITUDE_OFFSET 0x0f546 /* labelled arctanTable in the source */

static u32 sine_table[258];
static u32 angle_table[2048];
static u32 magnitude_table[2048];

/**
 * Widen a big-endian table to 32-bit entries
 *
 * Copies 16-bit words from the original data into an array of words that ARM2
 * can load in one instruction.
 *
 * \param[out] to   First entry to write.
 * \param[in]  from First big-endian word to read.
 * \param[in]  n    Number of entries.
 */
static void widen(u32 *to, const u8 *from, int n)
{
  for (; n > 0; n--, from += 2)
    *to++ = from[0] << 8 | from[1];
}

/**
 * Prepare the tables
 *
 * Widens the sine, angle and magnitude tables from the original data. Call
 * this before anything else here. The tables do not change afterwards, so
 * every game shares them.
 *
 * \param[in] game_data The original program's data.
 */
void maths_init(const u8 *game_data)
{
  widen(sine_table, game_data + SINE_OFFSET, 258);
  widen(angle_table, game_data + ANGLE_OFFSET, 2048);
  widen(magnitude_table, game_data + MAGNITUDE_OFFSET, 2048);
}

/**
 * Look up a sine or a cosine
 *
 * Serves both calculateSine and calculateCosine, which differ only in the
 * phase. Finds the entry for the angle within its quadrant, interpolates with
 * the low six bits, then applies the sign of the half turn.
 *
 * \param[in] angle Angle, 16 bits.
 * \param[in] phase 0 for a sine or $4000 for a cosine.
 *
 * \return          Sine or cosine, 1.15 fixed point.
 */
static int wave(int angle, int phase)
{
  u32        a;     /* angle from the start of the table */
  const u32 *entry; /* table entry at or below the angle */
  u32        value; /* magnitude of the result */

  a = angle & 0x3fff;
  if ((angle & 0x4000) == phase)
    a = 0x4000 - a;
  entry  = sine_table + (a >> 6);
  value  = ((entry[0] - entry[1]) & 0xffff) * ((a & 63) << 10) >> 16;
  value  = ((entry[0] - value) & 0xffff) >> 1;
  angle ^= (angle & phase) << 1;
  return angle & 0x8000 ? -(int)value : (int)value;
}

/**
 * calculateSine: Calculate a sine
 *
 * Interpolates between the entries of the sine table.
 *
 * \param[in] angle Angle, 16 bits.
 *
 * \return          Sine, 1.15 fixed point.
 */
int sine(int angle)
{
  return wave(angle, 0);
}

/**
 * calculateCosine: Calculate a cosine
 *
 * Interpolates between the entries of the sine table.
 *
 * \param[in] angle Angle, 16 bits.
 *
 * \return          Cosine, 1.15 fixed point.
 */
int cosine(int angle)
{
  return wave(angle, 0x4000);
}

/**
 * Divide as DIVU does
 *
 * Divides n << 16 by d. On overflow the 68000 leaves the low word of the
 * dividend, which is 0.
 *
 * Conv: Works out only the 11 highest bits, as no table uses the others. That
 *       is much faster on an ARM2 than a full division.
 *
 * \param[in] n Dividend, before the shift.
 * \param[in] d Divisor.
 *
 * \return      Quotient, 0.11 fixed point, or 0 on overflow.
 */
static inline u32 divide(u32 n, u32 d)
{
  u32 quotient; /* bits found so far */

  if (n >= d)
    return 0;
  n        <<= 11;
  quotient   = 0;
#define BIT(k)                                                                 \
  if (n >= d << (k))                                                           \
  {                                                                            \
    n        -= d << (k);                                                      \
    quotient |= 1u << (k);                                                     \
  }
  BIT(10)
  BIT(9)
  BIT(8)
  BIT(7)
  BIT(6)
  BIT(5)
  BIT(4)
  BIT(3)
  BIT(2)
  BIT(1)
  BIT(0)
#undef BIT
  return quotient;
}

/**
 * calculateDivision: Find the direction of a vector
 *
 * Divides the smaller side by the larger, looks up the angle for that ratio,
 * then reflects it into the right octant.
 *
 * Conv: The original returns the angle in D0 and the ratio in D7. Both are
 *       returned in a structure.
 *
 * \param[in] x Horizontal side, 16 bits.
 * \param[in] y Vertical side, 16 bits.
 *
 * \return      Angle and ratio of the sides. The ratio suits magnitude().
 */
polar_t angle_of(int x, int y)
{
  int     ax;    /* absolute value of x */
  int     ay;    /* absolute value of y */
  polar_t out;   /* result */
  int     angle; /* angle being built up */

  ax = (s16)(x < 0 ? -x : x);
  ay = (s16)(y < 0 ? -y : y);
  if (ay < ax)
  {
    out.ratio = divide(ay, ax);
    angle     = angle_table[out.ratio];
    if ((x ^ y) >= 0)
      angle = -angle;
    angle += x < 0 ? 0xc000 : 0x4000;
  }
  else
  {
    if (ax == ay)
    {
      out.ratio = 0x7ff;
      angle     = 0x2000;
    }
    else
    {
      out.ratio = divide(ax & 0xffff, ay & 0xffff);
      angle     = angle_table[out.ratio];
    }
    if ((x ^ y) < 0)
      angle = -angle;
    if (y < 0)
      angle += 0x8000;
  }
  out.angle = (s16)angle;
  return out;
}

/**
 * calculateVectorMagnitude: Find the length of a vector
 *
 * Adds to the larger side a part of the smaller side which depends on the
 * ratio between them.
 *
 * \param[in] x     Horizontal side, 16 bits.
 * \param[in] y     Vertical side, 16 bits.
 * \param[in] ratio Ratio of the sides, from angle_of().
 *
 * \return          Length, 16 bits.
 */
int magnitude(int x, int y, unsigned ratio)
{
  int small; /* smaller side */
  int large; /* larger side */
  int swap;  /* holds a side during the exchange */

  small = (s16)(x < 0 ? -x : x);
  large = (s16)(y < 0 ? -y : y);
  if (large < small)
  {
    swap  = small;
    small = large;
    large = swap;
  }
  return (s16)((magnitude_table[ratio] * (small & 0xffff) >> 16) + large);
}

/**
 * generateRandomNumber: Make the next random number
 *
 * Steps the five-byte shift register. Each game has its own, so that replays
 * and several games stay independent.
 *
 * \param[in,out] random Shift register.
 *
 * \return               Random number, 0 to 255.
 */
int next_random(random_state_t *random)
{
  int out; /* new low byte, which is also the result */

  out           = (random->high & 0xffff) >> 4;
  out          ^= random->high >> 17 & 0xff;
  random->high  = random->high << 8 | random->low;
  random->low   = out;
  return out;
}
