/**
 * Position.h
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

#ifndef STUNTCARRACER_POSITION_H
#define STUNTCARRACER_POSITION_H

#include "StuntCarRacer/Engine/State.h"

/* ----------------------------------------------------------------------- */

/**
 * Work out the camera's place and direction.
 *
 * \param[in,out] state Game state.
 */
void calculate_camera_transform(scrstate_t *state);

/**
 * Find where the player is on the track.
 *
 * \param[in,out] state Game state.
 *
 * \return 1, or 0 if the car is off the map.
 */
int locate_player(scrstate_t *state);

/**
 * Put the car above the road.
 *
 * Finds a suitable segment, at or before the one given, then hangs the car
 * above it, ready to be lowered.
 *
 * \param[in,out] state Game state.
 * \param[in] segment   Segment.
 */
void place_player(scrstate_t *state, int segment);

/**
 * Prepare to turn a segment to the view's direction.
 *
 * Call it before centre_transform.
 *
 * \param[in,out] state Game state.
 * \param[in] segment   Segment.
 */
void transform_segment(scrstate_t *state, int segment);

/**
 * Turn a point of a segment to the view's direction.
 *
 * The point is in the track data of the segment given to transform_segment.
 *
 * \param[in,out] state Game state.
 * \param[in] a         X in the segment.
 * \param[in] b         Y in the segment.
 * \param[out] x        X relative to the camera.
 * \param[out] y        Y relative to the camera.
 */
void centre_transform(scrstate_t *state, int a, int b, int *x, int *y);

#endif /* STUNTCARRACER_POSITION_H */
