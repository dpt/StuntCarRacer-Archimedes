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
 * Compare the league with the original's, from random standings and results,
 * with one to eight players.
 *
 * Usage: test-league MEMORY.mem
 */

#include "Oracle.h"
#include "Compare.h"
#include "StuntCarRacer/Engine/League.h"
#include "StuntCarRacer/Engine/Maths.h"

#define ROUNDS 20000

static u32 seed = 1;

void scr_play_sample(scrstate_t *from, int number)
{
  (void)from;
  (void)number;
}

static int chance(int limit)
{
  seed = seed * 1664525 + 1013904223;
  return (seed >> 8) % limit;
}

/* Put 0 to 11 in a random order. */
static void shuffle(int *order)
{
  int i, j, t;

  for (i = 0; i < DRIVERS; i++)
    order[i] = i;
  for (i = DRIVERS - 1; i > 0; i--)
  {
    j        = chance(i + 1);
    t        = order[i];
    order[i] = order[j];
    order[j] = t;
  }
}

static void randomise(void)
{
  int i;

  shuffle(state->league_standings);
  shuffle(state->sorted_standings);
  for (i = 0; i < DRIVERS; i++)
  {
    state->race_wins[i]    = chance(4);
    state->fastest_laps[i] = chance(4);
    state->races_driven[i] = chance(5);
  }
  state->additional_player_count = chance(2) ? chance(8) : 0;
  state->current_division        = chance(4);
  state->shown_division          = chance(4);
  state->current_player_context  = chance(2) * SUPER_LEAGUE;
  state->hole_rendering_position = chance(11);
  state->current_track_id        = chance(8);
  state->car_rotation            = chance(3);
  state->remaining_races         = chance(2);
  state->race_outcome_flags      = chance(4) << 6;
  state->current_race_number =
      chance(state->additional_player_count ? state->additional_player_count + 1
                                            : SEASON_RACES);
  state->random.high = chance(1 << 24) * 77;
  state->random.low  = chance(256);
  for (i = 0; i < 12; i++)
    state->lap_record_name[i] = 'A' + chance(26);
  for (i = 0; i < 24; i++)
    state->lap_seconds[i] = chance(60);
}

int main(int argc, char **argv)
{
  static const char *const names[] = {"initializeGameTables",
                                      "randomizeCarAssignments",
                                      "configurePlayersAndCars",
                                      "setupRandomRaceParameters",
                                      "updateLeagueStandingsAfterRace",
                                      "transferLapRecords",
                                      "transferLapRecords"};
  static u8                copy[GAME_SIZE];
  u32                      entry[7], laps, races;
  u8                      *game;
  long                     size;
  int                      n, what, failed;
  size_t                   f;

  if (argc != 2)
    return 2;
  start("data/StuntCarRacer.slave", "data/game.decrypted");
  for (n = 0; n < 7; n++)
    entry[n] = symbol(names[n]);
  memcpy(mem, load(argv[1], &size), MEM_SIZE);
  game      = mem + game_base;
  game_data = load("data/game.decrypted", &size);
  laps      = symbol("lapRecordTable");
  races     = symbol("raceRecordTable");
  memcpy(mem + symbol("playerNamesBuffer"), game_data + 0x105aa, 0xe0);
  put32(symbol("saveLapRecords"), 0);
  maths_init(game);
  state  = games;
  failed = 0;
  clear_records(state);
  memcpy(mem + laps, state->lap_records, RECORDS_SIZE);
  memcpy(mem + races, state->race_records, RECORDS_SIZE);
  for (n = 0; n < ROUNDS && failed < 5; n++)
  {
    load_state(game);
    randomise();
    what = n % 7;
    /* The standings change only at the end of a single player's season, which
     * starts with a place that the division really has. */
    if (what == 4)
      state->additional_player_count = 0;
    state->current_player_id = 11;
    store_state(game);
    memcpy(copy, game, GAME_SIZE);
    m68k_set_reg(M68K_REG_D0, what == 6 ? 0x80 : 0);
    m68k_set_reg(M68K_REG_D1, 0);
    m68k_set_reg(M68K_REG_D2, 0);
    if (what == 4)
    {
      state->shown_division = state->current_division;
      store_state(game);
    }
    call(entry[what]);
    switch (what)
    {
    case 0: clear_results(state); break;
    case 1: start_series(state); break;
    case 2: choose_drivers(state); break;
    case 3: count_race(state); break;
    case 4: end_season(state); break;
    case 5: keep_records(state); break;
    case 6: fetch_records(state); break;
    }
    store_state(copy);
    for (f = 0; f < sizeof(fields) / sizeof(*fields); f++)
      if (strcmp(fields[f].name, "shown_division") &&
          memcmp(copy + fields[f].offset,
                 game + fields[f].offset,
                 fields[f].bytes))
      {
        printf("round %d %s: %s differs\n", n, names[what], fields[f].name);
        failed++;
      }
    if (memcmp(copy + 0x53ea2, game + 0x53ea2, 5) ||
        memcmp(mem + laps, state->lap_records, RECORDS_SIZE) ||
        memcmp(mem + races, state->race_records, RECORDS_SIZE) ||
        out_of_range())
    {
      printf("round %d %s: random numbers or records differ\n", n, names[what]);
      failed++;
    }
  }
  printf("league: %d differences in %d rounds\n", failed, n);
  return failed != 0;
}
