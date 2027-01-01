/**
 * Input.h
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

#ifndef STUNTCARRACER_INPUT_H
#define STUNTCARRACER_INPUT_H

#include "StuntCarRacer/Engine/State.h"

/* ----------------------------------------------------------------------- */

/**
 * Act on the player's controls.
 *
 * \param[in,out] state Game state.
 */
void process_player_input(scrstate_t *state);

/**
 * Change the engine's pitch.
 *
 * \param[in,out] state Game state.
 */
void update_engine_pitch(scrstate_t *state);

#endif /* STUNTCARRACER_INPUT_H */
