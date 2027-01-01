/**
 * Scene.h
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
 * The road as seen from the car: the points of its cross-sections, then the
 * lines between them, clipped to the view and listed from near to far.
 */

#ifndef STUNTCARRACER_SCENE_H
#define STUNTCARRACER_SCENE_H

#include "C99/Types.h"

#include "StuntCarRacer/Engine/State.h"

/* ----------------------------------------------------------------------- */

#define VIEW_WIDTH  256
#define VIEW_HEIGHT 128

/* A line is a flag byte and, in the low bits, its place in line_buffer. There
 * it has the lower and upper y, the x at each of these, then the x on each row
 * from the bottom up, and LINE_END. */
#define NO_LINE              0x80000000u
#define LINE_AT(state, line) ((state)->line_buffer + ((line) & 0xffff))
#define LINE_OUTSIDE         0x80 /* with an outcode */
#define LINE_SWAPPED         0x40 /* its first end is the upper one */
#define LINE_END             (-0x8000)

/* ----------------------------------------------------------------------- */

/**
 * List the cross-sections for the distance.
 *
 * Call it once for each track.
 *
 * \param[in,out] state Game state.
 */
void build_far_points(scrstate_t *state);

/**
 * Make the lines of the road.
 *
 * \param[in,out] state Game state.
 */
void build_scene(scrstate_t *state);

/**
 * Make the lines of one segment.
 *
 * This is for the track preview.
 *
 * \param[in,out] state Game state.
 * \param[in] segment   Segment.
 */
void build_preview_segment(scrstate_t *state, int segment);

/**
 * Make the lines of the opponent's car.
 *
 * Sets opponent_lines.
 *
 * \param[in,out] state Game state.
 */
void build_opponent(scrstate_t *state);

/**
 * Roll a point with the view.
 *
 * \param[in,out] state Game state.
 * \param[in] point     Point.
 */
void roll_point(scrstate_t *state, int point);

/**
 * Make a line between two points.
 *
 * \param[in,out] state    Game state.
 * \param[in] from         Point at the first end.
 * \param[in] to           Point at the second end.
 * \param[in] whole_height Non-zero to leave out the rows beyond the sides.
 *
 * \return Line, or NO_LINE if there is no room.
 */
u32 draw_line(scrstate_t *state, int from, int to, int whole_height);

#endif /* STUNTCARRACER_SCENE_H */
