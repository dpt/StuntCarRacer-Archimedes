/**
 * Opponent.h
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

#ifndef STUNTCARRACER_OPPONENT_H
#define STUNTCARRACER_OPPONENT_H

#include "StuntCarRacer/Engine/State.h"

/* ----------------------------------------------------------------------- */

/**
 * Run one step for the opponent.
 *
 * Call it after locate_player.
 *
 * \param[in,out] state Game state.
 * \param[in] on_map    What locate_player returned.
 */
void update_opponent(scrstate_t *state, int on_map);

/**
 * Put the opponent's car above the road.
 *
 * Uses its segment and lateral position.
 *
 * \param[in,out] state Game state.
 */
void place_opponent(scrstate_t *state);

/**
 * Find the edges of the road.
 *
 * Puts those at a distance along the current segment in points 0 to 3 of
 * track_coordinates_x and track_coordinates_y: left and right, then the next
 * two.
 *
 * \param[in,out] state Game state.
 * \param[in] distance  Cross-section.
 */
void find_road_edges(scrstate_t *state, int distance);

/**
 * Set a point between two others.
 *
 * Sets it part of the way from point a to point b or, if beyond, the same way
 * on from point b.
 *
 * \param[in,out] state Game state.
 * \param[in] to        Point to set.
 * \param[in] a         First point.
 * \param[in] b         Second point.
 * \param[in] fraction  Part of the way, 0.8 fixed point.
 * \param[in] beyond    Non-zero to go on from point b.
 */
void interpolate_point(
    scrstate_t *state, int to, int a, int b, int fraction, int beyond);

#endif /* STUNTCARRACER_OPPONENT_H */
