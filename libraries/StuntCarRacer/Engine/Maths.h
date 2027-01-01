/**
 * Maths.h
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

#ifndef STUNTCARRACER_MATHS_H
#define STUNTCARRACER_MATHS_H

#include "C99/Types.h"

/* ----------------------------------------------------------------------- */

/**
 * The game's random state: five bytes, saved and restored for replays.
 */
typedef struct random_state
{
  u32 high; /* randomSeed1 and randomSeed2 */
  u8  low;  /* randomSeed3 */
} random_state_t;

/**
 * The direction of a vector. It fits one register, to return it faster.
 */
typedef struct polar
{
  signed int   angle : 16; /* $4000 is a quarter turn */
  unsigned int ratio : 16; /* smaller / larger side, 0.11 fixed point */
} polar_t;

/* ----------------------------------------------------------------------- */

/**
 * Widen the tables from the original data.
 *
 * Call it before any other routine here.
 *
 * \param[in] game_data The original program's data.
 */
void maths_init(const u8 *game_data);

/**
 * Look up a sine.
 *
 * \param[in] angle 16-bit angle.
 *
 * \return Sine, 1.15 fixed point.
 */
int sine(int angle);

/**
 * Look up a cosine.
 *
 * \param[in] angle 16-bit angle.
 *
 * \return Cosine, 1.15 fixed point.
 */
int cosine(int angle);

/**
 * Find the direction of a vector.
 *
 * This is calculateDivision.
 *
 * \param[in] x X.
 * \param[in] y Y.
 *
 * \return Angle and ratio.
 */
polar_t angle_of(int x, int y);

/**
 * Find the length of a vector.
 *
 * This is calculateVectorMagnitude.
 *
 * \param[in] x     X.
 * \param[in] y     Y.
 * \param[in] ratio Ratio from angle_of.
 *
 * \return Length.
 */
int magnitude(int x, int y, unsigned ratio);

/**
 * Step the random numbers.
 *
 * \param[in,out] random Random state.
 *
 * \return Random number.
 */
int next_random(random_state_t *random);

#endif /* STUNTCARRACER_MATHS_H */
