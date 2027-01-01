/**
 * Physics.h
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

#ifndef STUNTCARRACER_PHYSICS_H
#define STUNTCARRACER_PHYSICS_H

#include "StuntCarRacer/Engine/State.h"

/* ----------------------------------------------------------------------- */

/* Steps per original step; the original ran at about 8 steps a second. */
#define FRAMERATE_MULTIPLIER 6
#define TIMESTEP_FACTOR      (0xee / FRAMERATE_MULTIPLIER)

/* Wheels, in the order of the arrays. */
enum
{
  FRONT_LEFT,
  FRONT_RIGHT,
  REAR
};

/* ----------------------------------------------------------------------- */

/**
 * Find the part of a rate that one step takes.
 *
 * \param[in] v Rate.
 *
 * \return Change in one step.
 */
static inline int per_step(int v)
{
  return v * TIMESTEP_FACTOR >> 8;
}

/**
 * Run one step of the physics.
 *
 * \param[in,out] state Game state.
 */
void update_game_physics(scrstate_t *state);

/**
 * Work out the rotations.
 *
 * Makes the products of the sines and cosines of the car's angles.
 *
 * \param[in,out] state Game state.
 */
void calculate_matrices(scrstate_t *state);

/**
 * Find the height of the road.
 *
 * Finds the height between four points, which are on the left and right edges,
 * then the next left and right. The fractions across and along are
 * lateral_track_position and the low byte of forward_position_intermediate.
 *
 * \param[in,out] state Game state.
 * \param[in] point     Heights of the four points.
 *
 * \return Height, times 256.
 */
int surface_height(scrstate_t *state, const int *point);

#endif /* STUNTCARRACER_PHYSICS_H */
