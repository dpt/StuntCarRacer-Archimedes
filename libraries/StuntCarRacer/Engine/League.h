/**
 * League.h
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

#ifndef STUNTCARRACER_LEAGUE_H
#define STUNTCARRACER_LEAGUE_H

#include "StuntCarRacer/Engine/State.h"

/* ----------------------------------------------------------------------- */

#define DIVISIONS     4
#define FIRST_HOLE    10 /* hole_rendering_position with no damage */
#define SUPER_LEAGUE  11 /* current_player_context */
#define SEASON_RACES  6  /* with one player */
#define SEASON_SERIES 4  /* race_series_counter, with several players */

/* ----------------------------------------------------------------------- */

/**
 * Find the drivers of a division.
 *
 * With several players, there is one division for them all.
 *
 * \param[in]  state    Game state.
 * \param[in]  division Division, where 0 is division 4.
 * \param[out] first    Place of its leader in the standings.
 *
 * \return Place after that of its last driver.
 */
int division_places(const scrstate_t *state, int division, int *first);

/**
 * Forget the results of the season.
 *
 * \param[in,out] state Game state.
 */
void clear_results(scrstate_t *state);

/**
 * Put the player at the foot of division 4.
 *
 * \param[in,out] state Game state.
 */
void start_career(scrstate_t *state);

/**
 * Start a series of races.
 *
 * With several players, this chooses the two cars that the computer drives.
 *
 * \param[in,out] state Game state.
 */
void start_series(scrstate_t *state);

/**
 * Forget the times of the series.
 *
 * \param[in,out] state Game state.
 */
void clear_times(scrstate_t *state);

/**
 * Choose the track of the next race.
 *
 * \param[in,out] state    Game state.
 * \param[in]     division Division, where 0 is division 4.
 * \param[in]     which    Which of its two tracks.
 */
void choose_track(scrstate_t *state, int division, int which);

/**
 * Give the bonus points of a series with several players.
 *
 * \param[in,out] state Game state.
 */
void give_bonuses(scrstate_t *state);

/**
 * Choose the drivers of the next race.
 *
 * Takes the division from shown_division.
 *
 * \param[in,out] state Game state.
 */
void choose_drivers(scrstate_t *state);

/**
 * Sort the standings of a division.
 *
 * Takes the division from shown_division.
 *
 * \param[in,out] state Game state.
 */
void sort_standings(scrstate_t *state);

/**
 * Count the results of a race.
 *
 * Every division has a race. Those without the player are decided by skill
 * and luck.
 *
 * \param[in,out] state Game state.
 */
void count_race(scrstate_t *state);

/**
 * End the season.
 *
 * Moves drivers between the divisions.
 *
 * \param[in,out] state Game state.
 */
void end_season(scrstate_t *state);

/**
 * Keep the condition that the season starts in.
 *
 * \param[in,out] state Game state.
 */
void keep_season(scrstate_t *state);

/**
 * Go back to the start of the season.
 *
 * \param[in,out] state Game state.
 *
 * \return Non-zero if the start was kept.
 */
int replay_season(scrstate_t *state);

/**
 * Make empty tables of records.
 *
 * \param[in,out] state Game state.
 */
void clear_records(scrstate_t *state);

/**
 * Keep the records of the track.
 *
 * \param[in,out] state Game state.
 */
void keep_records(scrstate_t *state);

/**
 * Fetch the records of the track.
 *
 * \param[in,out] state Game state.
 */
void fetch_records(scrstate_t *state);

#endif /* STUNTCARRACER_LEAGUE_H */
