/**
 * Track.h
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

#ifndef STUNTCARRACER_TRACK_H
#define STUNTCARRACER_TRACK_H

#include "C99/Types.h"

#include "StuntCarRacer/Engine/State.h"

/* ----------------------------------------------------------------------- */

#define GEOMETRY_TYPES 0x109c2 /* bit 7: the car cannot start here */

/* ----------------------------------------------------------------------- */

/**
 * Prepare the state of a game.
 *
 * Call it before any other routine.
 *
 * \param[in,out] state Game state.
 */
void init_game(scrstate_t *state);

/**
 * Load the current track.
 *
 * \param[in,out] state Game state.
 */
void load_track(scrstate_t *state);

/**
 * Build the map of the segments.
 *
 * \param[in,out] state Game state.
 */
void build_segment_grid(scrstate_t *state);

/**
 * Load the details of a segment.
 *
 * \param[in,out] state Game state.
 * \param[in] segment   Segment.
 */
void load_segment_configuration(scrstate_t *state, int segment);

/**
 * Go to the next segment.
 *
 * \param[in,out] state Game state.
 */
void advance_segment(scrstate_t *state);

/**
 * Go to the previous segment.
 *
 * \param[in,out] state Game state.
 */
void retreat_segment(scrstate_t *state);

/**
 * Find the heights of one edge of the road.
 *
 * \param[in] side 0 or 1.
 *
 * \return First height, for stored_height().
 */
const u8 *edge_heights(scrstate_t *state, int side);

/**
 * Read a height as it is stored, of one or two bytes.
 *
 * \param[in] p       From edge_heights().
 * \param[in] is_long Non-zero if the format flag is negative.
 * \param[in] number  Cross-section in the segment.
 *
 * \return Height, before the height of the segment is added.
 */
static inline int stored_height(const u8 *p, int is_long, int number)
{
  if (is_long)
    return (p[number * 2] & 0x7f) << 8 | p[number * 2 + 1];
  return (p[number] << 1 & 0xe0) | (p[number] & 0x0f) << 8;
}

/**
 * Read a height from the track data.
 *
 * \param[in,out] state Game state.
 * \param[in] index     Point of the current segment.
 *
 * \return Height, before the height of the segment is added.
 */
int raw_point(scrstate_t *state, int index);

/**
 * Check whether to draw a cross-section far away.
 *
 * \param[in,out] state Game state.
 * \param[in] number    Cross-section of the current segment.
 *
 * \return Non-zero if it is marked.
 */
int segment_point_is_kept(scrstate_t *state, int number);

/**
 * Find the height of a point of the road.
 *
 * \param[in,out] state Game state.
 * \param[in] index     Point of the current segment.
 *
 * \return Height in the units of the car's position.
 */
int track_point(scrstate_t *state, int index);

/**
 * Forget the segments worked out so far.
 *
 * \param[in,out] state Game state.
 */
void clear_segment_flags(scrstate_t *state);

/**
 * Move the drawbridge.
 *
 * Call it once for each picture.
 *
 * \param[in,out] state Game state.
 *
 * \return 1 if it moved, or 0.
 */
int animate_drawbridge(scrstate_t *state);

/**
 * Find a place in the track data.
 *
 * The data is little-endian.
 *
 * \param[in] offset Offset.
 *
 * \return Address of the data.
 */
const u8 *geometry(int offset);

/**
 * Read a word of the track data.
 *
 * \param[in] p Address of the word.
 *
 * \return Word, sign-extended.
 */
static inline int word_at(const u8 *p)
{
  return W(p[1] << 8 | p[0]);
}

#endif /* STUNTCARRACER_TRACK_H */
