/**
 * Create.c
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
 * Create and destroy games, and set them up for a race.
 *
 * Each game is a scrstate_t of its own. The tables made from the original data
 * are shared between all games.
 */

#include <stddef.h>
#include <stdlib.h>

#include "StuntCarRacer/StuntCarRacer.h"

#include "StuntCarRacer/Engine/Maths.h"
#include "StuntCarRacer/Engine/Picture.h"
#include "StuntCarRacer/Engine/State.h"
#include "StuntCarRacer/Engine/Track.h"

/* ----------------------------------------------------------------------- */

#define FIRST_HOLE   10   /* hole_rendering_position with no damage */
#define SUPER_LEAGUE 11   /* current_player_context */
#define RACE         0x80 /* selected_track_in_division, against an opponent */

/* ----------------------------------------------------------------------- */

/**
 * Create a game
 *
 * Allocates the state and puts it in the condition that the original starts
 * in. Makes the shared tables when the data was not seen before.
 *
 * \param[in] data    The original program's data, which must outlive the game.
 * \param[in] seed    Seed for the random numbers.
 * \param[in] screen0 First screen to draw in.
 * \param[in] screen1 Second screen to draw in.
 *
 * \return            New game, or NULL if there is no memory.
 */
scrstate_t *scr_create(const u8 *data, u32 seed, u32 *screen0, u32 *screen1)
{
  scrstate_t *state; /* new game */

  state = malloc(sizeof(*state));
  if (state == NULL)
    return NULL;

  if (game_data != data)
  {
    game_data = data;
    maths_init(data);
    load_graphics();
  }
  init_game(state);
  state->screen[0]               = screen0;
  state->screen[1]               = screen1;
  state->hole_rendering_position = FIRST_HOLE;
  state->saved_random_seed1      = seed;

  return state;
}

/**
 * Destroy a game
 *
 * Releases the state. The screens and the data belong to the caller.
 */
void scr_destroy(scrstate_t *state)
{
  free(state);
}

/**
 * Choose the next race
 *
 * Sets the track, the opponent and the league. Call this before
 * scr_prepare_track().
 *
 * \param[in] track           Track number, 0 to 7.
 * \param[in] opponent        Opponent number, or SCR_PRACTICE to drive alone.
 * \param[in] is_super_league Non-zero to race in the super league.
 */
void scr_set_race(scrstate_t *state,
                  int         track,
                  int         opponent,
                  int         is_super_league)
{
  state->current_track_id           = track;
  state->selected_track_in_division = opponent == SCR_PRACTICE ? 0 : RACE;
  if (opponent != SCR_PRACTICE)
    state->opponent_id = opponent;
  state->current_player_context = is_super_league ? SUPER_LEAGUE : 0;
}

/**
 * Set the player's controls
 *
 * The controls stay in force until the next call.
 *
 * \param[in] controls SCR_INPUT_* flags.
 */
void scr_set_controls(scrstate_t *state, int controls)
{
  state->input_state_flags = controls;
}
