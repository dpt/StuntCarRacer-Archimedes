/**
 * Race.h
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
 * Call the routines for each picture after the steps of the simulation. The
 * host puts the number of 50ths of a second since the last picture in
 * frames_since_copperlist_update, and counts creaking_sound_cooldown_timer
 * down to zero at 50 Hz.
 */

#ifndef STUNTCARRACER_RACE_H
#define STUNTCARRACER_RACE_H

#include "StuntCarRacer/Engine/State.h"

/* ----------------------------------------------------------------------- */

#define LAPS 4 /* in a race */

/* Slots for times: 0 to 11 hold the drivers' best laps, and the next 12 their
 * totals. */
enum
{
  PLAYER,
  OPPONENT,
  FASTEST_LAP,
  TOTALS   = 12,
  BEST_LAP = 12,
  BEST_RACE,
  LAP_RECORD,
  RACE_RECORD
};

/* ----------------------------------------------------------------------- */

/**
 * Prepare for a race.
 *
 * Clears the state, then places the opponent and the player.
 *
 * \param[in,out] state Game state.
 */
void prepare_race(scrstate_t *state);

/**
 * Add to the damage.
 *
 * Call it once for each picture.
 *
 * \param[in,out] state Game state.
 */
void update_damage(scrstate_t *state);

/**
 * Update the clocks and laps.
 *
 * Call it once for each picture.
 *
 * \param[in,out] state Game state.
 */
void update_timers(scrstate_t *state);

/**
 * Test whether the race is over.
 *
 * The player loses if nobody finished.
 *
 * \param[in,out] state Game state.
 *
 * \return Non-zero if it is over.
 */
int race_over(scrstate_t *state);

/**
 * Test whether the opponent leads.
 *
 * \param[in,out] state Game state.
 *
 * \return Non-zero if it leads.
 */
int opponent_leads(scrstate_t *state);

/**
 * Test whether to put the car back on the track.
 *
 * It goes back at last_valid_segment_index.
 *
 * \param[in,out] state Game state.
 *
 * \return Non-zero if it is time to.
 */
int car_needs_replacing(scrstate_t *state);

#endif /* STUNTCARRACER_RACE_H */
