/**
 * League.c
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
 * The league: who drives, who wins and who moves between the divisions.
 *
 * A single player has a career among eleven computer drivers, in four
 * divisions of three. Several players share one division with two computer
 * drivers, and change places at the same computer.
 */

#include "StuntCarRacer/Engine/League.h"
#include "StuntCarRacer/Engine/Maths.h"
#include "StuntCarRacer/Engine/Race.h"
#include "StuntCarRacer/Engine/State.h"

/* ----------------------------------------------------------------------- */

/* Offsets in the game data. */
#define DIVISION_PLACES 0x4c442 /* divisionBaseOffsets */
#define FIRST_DRIVERS   0x4c4c8 /* player1OpponentIndices */
#define SECOND_DRIVERS  0x4c4ce /* player2OpponentIndices */
#define SKILLS          0x4c3f4 /* aiBaseSkillTable */
#define PLAYER_NAMES    0x105ab /* playerNames */
#define PLACE_DIVISIONS 0x563c6 /* lbL0563C6 */
#define RECORD_TRACKS   0x561c2 /* trackIDLookupTable, its own inverse */

#define YOU           11   /* driver, with a single player */
#define RECORD_NAME   12   /* characters in the name of a record */
#define SERIES_TIMES  0x18 /* slots for times that a series clears */
#define NO_TIME       9    /* minutes */
#define NO_TIME_SLOTS 0x10

/* ----------------------------------------------------------------------- */

/**
 * Get a random byte
 *
 * This is the low byte of the next number.
 *
 * \return Random number.
 */
static int random_byte(scrstate_t *state)
{
  return LOW(next_random(&state->random));
}

/**
 * setupGameConfiguration: Find the drivers of a division
 *
 * With several players, there is one division for them all.
 *
 * \param[in]  division Division, where 0 is division 4.
 * \param[out] first    Place of its leader in the standings.
 *
 * \return              Place after that of its last driver.
 */
int division_places(const scrstate_t *state, int division, int *first)
{
  if (state->additional_player_count)
  {
    *first = YOU - state->additional_player_count;
    return DRIVERS;
  }
  *first = game_data[DIVISION_PLACES + division];
  return *first + 3;
}

/**
 * initializeGameTables: Forget the results of the season
 *
 * Also mends the cars and returns to the first race.
 */
void clear_results(scrstate_t *state)
{
  int i; /* driver */

  state->current_race_number = 0;
  state->race_series_counter = 0;
  for (i = 0; i < DRIVERS; i++)
  {
    state->race_wins[i]             = 0;
    state->fastest_laps[i]          = 0;
    state->races_driven[i]          = 0;
    state->ranking_scores[i]        = 0;
    state->sorted_standings[i]      = i;
    state->player_hole_positions[i] = FIRST_HOLE;
  }
}

/**
 * initializeGameData: Put the player at the foot of the league
 *
 * The parts of the original that clear the simulation are in init_game() and
 * prepare_race().
 */
void start_career(scrstate_t *state)
{
  int i; /* driver */

  for (i = 0; i < DRIVERS; i++)
  {
    state->league_standings[i] = i;
    state->ai_skill_levels[i]  = 0;
    random_byte(state);
  }
  state->current_division        = 0;
  state->current_player_context  = 0;
  state->hole_rendering_position = FIRST_HOLE;
  clear_results(state);
}

/**
 * randomizeCarAssignments: Start a series of races
 *
 * With several players, this chooses the two cars that the computer drives.
 */
void start_series(scrstate_t *state)
{
  int i;     /* computer's car */
  int j;     /* character */
  int which; /* driver within the division */

  state->race_series_progress = 0;
  if (state->additional_player_count == 0)
  {
    state->race_count = SEASON_RACES;
    return;
  }

  state->remaining_races = 1;
  for (i = 1; i >= 0; i--)
  {
    which = i;
    if (state->current_division)
    {
      which = (random_byte(state) & 1) + 1 + state->car_rotation;
      if (which >= 3)
        which -= 3;
      state->car_rotation = which;
    }
    which += game_data[DIVISION_PLACES + state->current_division];
    state->driver_cars[i] = which;
    for (j = 0; j < NAME_SIZE - 1; j++)
      state->player_names[i * NAME_SIZE + j] =
          game_data[PLAYER_NAMES + which * NAME_SIZE + j];
  }
  state->race_count = state->additional_player_count + 1;
}

/**
 * gameStateTransition: Forget the times of the series
 *
 * Nobody holds the best times after this.
 */
void clear_times(scrstate_t *state)
{
  int i; /* slot */

  for (i = 0; i < SERIES_TIMES; i++)
  {
    state->lap_minutes[i]    = i < NO_TIME_SLOTS ? NO_TIME : 0;
    state->lap_seconds[i]    = 0;
    state->lap_hundredths[i] = 0;
  }
  state->best_lap_record_holder  = 0;
  state->best_race_record_holder = 0;
}

/**
 * setCurrentTrackID: Choose the track of the next race
 *
 * Each division has two tracks of its own.
 *
 * \param[in] division Division, where 0 is division 4.
 * \param[in] which    Which of its two tracks.
 */
void choose_track(scrstate_t *state, int division, int which)
{
  state->current_track_id = game_data[RECORD_TRACKS + division * 2 + which];
}

/**
 * displayRecordHolders: Give the bonus points
 *
 * Several players get points for the best race and the best lap of a series.
 */
void give_bonuses(scrstate_t *state)
{
  if (state->best_race_record_holder)
    state->race_wins[state->best_race_record_holder]++;
  if (state->best_lap_record_holder)
    state->fastest_laps[state->best_lap_record_holder]++;
  sort_standings(state);
}

/**
 * configurePlayersAndCars: Choose the drivers of the next race
 *
 * Takes the division from shown_division.
 */
void choose_drivers(scrstate_t *state)
{
  int first; /* place of the division's leader */

  division_places(state, state->shown_division, &first);
  if (state->additional_player_count)
  {
    state->player1_id        = YOU - state->current_race_number;
    state->player2_id        = state->remaining_races;
    state->current_player_id = state->player1_id;
    return;
  }
  state->player1_id =
      state->league_standings[first + game_data[FIRST_DRIVERS +
                                                state->current_race_number]];
  state->player2_id =
      state->league_standings[first + game_data[SECOND_DRIVERS +
                                                state->current_race_number]];
  state->current_player_id = YOU;
}

/**
 * setupRaceHandicapping: Count the result of a race
 *
 * Takes the player's own result from race_outcome_flags, and decides the
 * others.
 */
static void count_result(scrstate_t *state)
{
  int flags;    /* bit 7: player 1 won, bit 6: and had the fastest lap */
  int one;      /* player 1 */
  int two;      /* player 2 */
  int is_upset; /* player 1 wins */
  int winner;   /* driver */
  int fastest;  /* driver */

  flags = random_byte(state) < 0xa0 ? 0 : 0x40;
  one   = state->player1_id;
  two   = state->player2_id;
  state->races_driven[two]++;
  state->races_driven[one]++;
  if (two == state->current_player_id)
    flags = state->race_outcome_flags;
  else if (one == state->current_player_id)
    flags = state->race_outcome_flags ^ 0xc0;
  else
  {
    is_upset = state->ai_skill_levels[one] > state->ai_skill_levels[two];
    if (state->ai_skill_levels[one] == state->ai_skill_levels[two])
      is_upset = !(random_byte(state) & 1);
    if (is_upset)
      flags ^= 0xc0;
  }

  winner  = flags & 0x80 ? one : two;
  fastest = flags & 0x40 ? one : two;
  state->race_wins[winner]++;
  state->fastest_laps[fastest]++;
  if (state->shown_division == state->current_division)
  {
    state->race_winner    = winner;
    state->fastest_driver = fastest;
  }
}

/**
 * Compare two drivers
 *
 * A tie between several players goes to the later one, and any other tie is
 * decided by chance.
 *
 * \param[in] upper Driver in the higher place.
 * \param[in] lower Driver in the next place.
 *
 * \return          Non-zero if they must change places.
 */
static int is_out_of_order(scrstate_t *state, int upper, int lower)
{
  if (state->ranking_scores[upper] != state->ranking_scores[lower])
    return state->ranking_scores[upper] < state->ranking_scores[lower];
  if (state->race_wins[upper] != state->race_wins[lower])
    return state->race_wins[upper] < state->race_wins[lower];
  if (state->additional_player_count)
    return upper < lower;
  return random_byte(state) & 1;
}

/**
 * sortRaceResults: Sort the standings of a division
 *
 * Takes the division from shown_division.
 */
void sort_standings(scrstate_t *state)
{
  int *places;     /* sorted standings */
  int  first;      /* place of the division's leader */
  int  end;        /* place after its last driver */
  int  i;          /* place */
  int  driver;     /* driver to move */
  int  is_changed; /* drivers changed places */

  places = state->sorted_standings;
  end    = division_places(state, state->shown_division, &first);
  for (i = first; i < end; i++)
  {
    driver    = state->league_standings[i];
    places[i] = driver;
    state->ranking_scores[driver] =
        LOW(state->race_wins[driver] * 2 + state->fastest_laps[driver]);
  }
  do
  {
    is_changed = 0;
    for (i = first; i + 1 < end; i++)
      if (is_out_of_order(state, places[i], places[i + 1]))
      {
        driver        = places[i];
        places[i]     = places[i + 1];
        places[i + 1] = driver;
        is_changed    = 1;
      }
  } while (is_changed);
}

/**
 * setupRandomRaceParameters: Count the results of a race
 *
 * Every division has a race. Those without the player are decided by skill
 * and luck.
 */
void count_race(scrstate_t *state)
{
  int i; /* driver, then division */

  for (i = DRIVERS - 1; i >= 0; i--)
    state->ai_skill_levels[i] =
        LOW((random_byte(state) & 0x3f) + game_data[SKILLS + i]);
  for (i = 0; i < DIVISIONS; i++)
  {
    state->shown_division = i;
    if (state->additional_player_count && i != state->current_division)
      continue;
    choose_drivers(state);
    count_result(state);
    sort_standings(state);
  }
}

/**
 * updateLeagueStandingsAfterRace: End the season
 *
 * Moves drivers between the divisions. The top driver of each division goes up
 * and the last driver of the next goes down.
 */
void end_season(scrstate_t *state)
{
  int i;      /* division, then place */
  int first;  /* place of the division's leader */
  int driver; /* driver who goes up */

  for (i = 0; i < DRIVERS; i++)
    state->league_standings[i] = state->sorted_standings[i];
  for (i = DIVISIONS - 2; i >= 0; i--)
  {
    division_places(state, i, &first);
    driver                             = state->league_standings[first];
    state->league_standings[first]     = state->league_standings[first - 1];
    state->league_standings[first - 1] = driver;
  }

  if (state->sorted_standings[0] == state->current_player_id)
  {
    /* The champion goes to the super league, and stays there. */
    if (state->current_player_context == 0)
    {
      state->current_player_context = SUPER_LEAGUE;
      for (i = 0; i < DRIVERS; i++)
        state->league_standings[i] = i;
      state->current_division = 0;
    }
    state->hole_rendering_position = FIRST_HOLE;
    return;
  }

  for (i = DRIVERS - 1; i > 0; i--)
    if (state->league_standings[i] == state->current_player_id)
      break;
  state->current_division = game_data[PLACE_DIVISIONS + i];
  if (state->current_division == 0)
    state->hole_rendering_position = FIRST_HOLE;
}

/**
 * encodeOrDecodeLeagueData: Keep the condition that the season starts in
 *
 * The original hides these values. This does not.
 */
void keep_season(scrstate_t *state)
{
  season_t *season; /* where to keep it */
  int       i;      /* place */

  season = &state->season;
  for (i = 0; i < DRIVERS; i++)
    season->standings[i] = state->league_standings[i];
  season->division      = state->current_division;
  season->hole_position = state->hole_rendering_position;
  season->context       = state->current_player_context;
  season->is_kept       = 1;
}

/**
 * encodeOrDecodeLeagueData: Go back to the start of the season
 *
 * Changes nothing if no season was kept.
 *
 * \return Non-zero if the start was kept.
 */
int replay_season(scrstate_t *state)
{
  const season_t *season; /* where it was kept */
  int             i;      /* place */

  season = &state->season;
  if (!season->is_kept)
    return 0;
  for (i = 0; i < DRIVERS; i++)
    state->league_standings[i] = season->standings[i];
  state->current_division        = season->division;
  state->hole_rendering_position = season->hole_position;
  state->current_player_context  = season->context;
  return 1;
}

/**
 * Make empty tables of records
 *
 * Each name is a row of dashes and each time is 9 minutes, which means none.
 */
void clear_records(scrstate_t *state)
{
  int i; /* byte */
  int c; /* value for it */

  for (i = 0; i < RECORDS_SIZE; i++)
  {
    c = 0;
    if (i % NAME_SIZE < RECORD_NAME)
      c = '-';
    else if (i % NAME_SIZE == RECORD_NAME)
      c = NO_TIME;
    state->lap_records[i] = state->race_records[i] = c;
  }
}

/**
 * Find the records of the track
 *
 * The super league has its own, after the others.
 *
 * \return Place in the tables of records.
 */
static int find_records(const scrstate_t *state)
{
  return NAME_SIZE * (game_data[RECORD_TRACKS + state->current_track_id] +
                      (state->current_player_context ? 8 : 0));
}

/**
 * transferLapRecords: Keep the records of the track
 *
 * Copies them from the race to the tables.
 */
void keep_records(scrstate_t *state)
{
  u8 *lap;  /* record for a lap */
  u8 *race; /* record for a race */
  int i;    /* character */

  lap  = state->lap_records + find_records(state);
  race = state->race_records + find_records(state);
  for (i = 0; i < RECORD_NAME; i++)
  {
    *lap++  = state->lap_record_name[i];
    *race++ = state->race_record_name[i];
  }
  lap[0]  = state->lap_minutes[LAP_RECORD];
  lap[1]  = state->lap_seconds[LAP_RECORD];
  lap[2]  = state->lap_hundredths[LAP_RECORD];
  race[0] = state->lap_minutes[RACE_RECORD];
  race[1] = state->lap_seconds[RACE_RECORD];
  race[2] = state->lap_hundredths[RACE_RECORD];
}

/**
 * transferLapRecords: Fetch the records of the track
 *
 * Copies them from the tables to the race.
 */
void fetch_records(scrstate_t *state)
{
  const u8 *lap;  /* record for a lap */
  const u8 *race; /* record for a race */
  int       i;    /* character */

  lap  = state->lap_records + find_records(state);
  race = state->race_records + find_records(state);
  for (i = 0; i < RECORD_NAME; i++)
  {
    state->lap_record_name[i]  = *lap++;
    state->race_record_name[i] = *race++;
  }
  state->lap_minutes[LAP_RECORD]     = lap[0];
  state->lap_seconds[LAP_RECORD]     = lap[1];
  state->lap_hundredths[LAP_RECORD]  = lap[2];
  state->lap_minutes[RACE_RECORD]    = race[0];
  state->lap_seconds[RACE_RECORD]    = race[1];
  state->lap_hundredths[RACE_RECORD] = race[2];
}
