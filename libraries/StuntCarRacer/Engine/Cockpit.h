/**
 * Cockpit.h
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

#ifndef STUNTCARRACER_COCKPIT_H
#define STUNTCARRACER_COCKPIT_H

#include "C99/Types.h"

#include "StuntCarRacer/Engine/State.h"

/* ----------------------------------------------------------------------- */

/**
 * Draw the cockpit.
 *
 * Draws dust, the car, its wheels, chains and messages in front of the view.
 * Call it after paint_scene. The host shows only the parts of the screen in
 * Picture.h.
 *
 * \param[in,out] state  Game state.
 * \param[in,out] screen Picture.
 */
void draw_cockpit(scrstate_t *state, u32 *screen);

/**
 * Draw the wheels.
 *
 * The original has hardware sprites for these. Call it after draw_cockpit.
 *
 * \param[in,out] state  Game state.
 * \param[in,out] screen Picture.
 */
void draw_wheel_sprites(scrstate_t *state, u32 *screen);

/**
 * Draw the message, if there is one.
 *
 * \param[in,out] state  Game state.
 * \param[in,out] screen Picture.
 */
void draw_message(scrstate_t *state, u32 *screen);

/**
 * Turn the wheels.
 *
 * Call it 50 times a second.
 *
 * \param[in,out] state Game state.
 */
void turn_wheels(scrstate_t *state);

/**
 * Clear the dust.
 *
 * Call it at the start of a race.
 *
 * \param[in,out] state Game state.
 */
void clear_dust(scrstate_t *state);

/**
 * Move the wheels up and down.
 *
 * draw_cockpit does this itself.
 *
 * \param[in,out] state Game state.
 */
void update_suspension(scrstate_t *state);

#endif /* STUNTCARRACER_COCKPIT_H */
