/**
 * Display.h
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
 * What the simulation asks of the display. Panel.c does it. The crack and the
 * holes in the damage bar are both seen and used: a crack crosses a hole at
 * once, so the simulation has to know what the bar looks like.
 *
 * Positions are pixels in the original's 320 x 200 screen.
 */

#ifndef STUNTCARRACER_DISPLAY_H
#define STUNTCARRACER_DISPLAY_H

#include "StuntCarRacer/Engine/State.h"

/* ----------------------------------------------------------------------- */

/* Graphics that show who won the last lap and who leads. */
#define ICON_LEADER_PLAYER   0x0f
#define ICON_LEADER_OPPONENT 0x10
#define ICON_LAP_PLAYER      0x11
#define ICON_LAP_OPPONENT    0x12

/* ----------------------------------------------------------------------- */

/**
 * Test a pixel of the damage bar.
 *
 * \param[in,out] state Game state.
 * \param[in] x         X.
 * \param[in] y         Y.
 *
 * \return Non-zero if the pixel is not colour 0.
 */
int damage_bar_solid(scrstate_t *state, int x, int y);

/**
 * Draw a step of the crack.
 *
 * Draws black at y and y - 1, and the colour at y - 2.
 *
 * \param[in,out] state Game state.
 * \param[in] x         X.
 * \param[in] y         Y.
 * \param[in] colour    Colour.
 */
void draw_crack(scrstate_t *state, int x, int y, int colour);

/**
 * Draw a hole in the damage bar.
 *
 * \param[in,out] state Game state.
 * \param[in] position  Segment, 0 to 9.
 * \param[in] is_new    Non-zero for a hole made in this race.
 */
void draw_hole(scrstate_t *state, int position, int is_new);

/**
 * Draw a lap time.
 *
 * \param[in,out] state  Game state.
 * \param[in] slot       Slot of the time.
 * \param[in] row        0 for the upper row, 1 for the lower.
 * \param[in] hundredths Non-zero to show the hundredths.
 */
void draw_lap_time(scrstate_t *state, int slot, int row, int hundredths);

/**
 * Draw the number of the lap.
 *
 * \param[in,out] state Game state.
 * \param[in] lap       Lap.
 */
void draw_lap_number(scrstate_t *state, int lap);

/**
 * Draw an icon.
 *
 * \param[in,out] state Game state.
 * \param[in] icon      One of ICON_LEADER_PLAYER and the rest.
 */
void draw_icon(scrstate_t *state, int icon);

/**
 * Draw the boost that is left.
 *
 * \param[in,out] state Game state.
 */
void draw_fuel(scrstate_t *state);

#endif /* STUNTCARRACER_DISPLAY_H */
