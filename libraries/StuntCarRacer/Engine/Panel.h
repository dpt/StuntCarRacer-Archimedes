/**
 * Panel.h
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
 * These are the parts of a race's screen that stay from one picture to the
 * next: the background, the damage bar and the instruments. All are drawn in
 * both of state->screen. The rest of what Panel.c draws is in Display.h.
 */

#ifndef STUNTCARRACER_PANEL_H
#define STUNTCARRACER_PANEL_H

#include "StuntCarRacer/Engine/State.h"

/* ----------------------------------------------------------------------- */

/**
 * Draw the whole panel.
 *
 * Call it after prepare_race.
 *
 * \param[in,out] state Game state.
 */
void draw_panel(scrstate_t *state);

/**
 * Draw the speed.
 *
 * Call it once for each picture.
 *
 * \param[in,out] state Game state.
 */
void draw_speed(scrstate_t *state);

/**
 * Draw the distance to the opponent.
 *
 * Call it once for each picture.
 *
 * \param[in,out] state Game state.
 */
void draw_distance(scrstate_t *state);

#endif /* STUNTCARRACER_PANEL_H */
