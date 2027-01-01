/**
 * Screens.c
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
 * Compare the pages between races with the original's, with random leagues.
 *
 * Usage: test-screens MEMORY.mem [DIRECTORY]
 *
 * With a directory, also writes the first of each page there, as the 32,000
 * bytes of a MODE 9 screen.
 */

#include "Oracle.h"
#include "Compare.h"
#include "StuntCarRacer/Engine/League.h"
#include "StuntCarRacer/Engine/Maths.h"
#include "StuntCarRacer/Engine/Picture.h"
#include "StuntCarRacer/Engine/Race.h"
#include "StuntCarRacer/Engine/Screens.h"
#include "StuntCarRacer/Engine/Track.h"
#include "StuntCarRacer/StuntCarRacer.h"

#define ROUNDS 2000

enum
{
  MENUS,
  PLAYER_NAME,
  PORTRAITS,
  MATCHUP,
  NEW_RECORDS,
  ROUND,
  DIVISION_TABLE,
  POINTS,
  TIMES,
  BONUSES,
  SEASON_END,
  ALL_RECORDS,
  PICTURES,
  KINDS
};

static const char *const names[KINDS] = {"displayMenu",
                                         "runPlayerNameEntry",
                                         "displaySinglePlayerResults",
                                         "displayRaceMatchupScreen",
                                         "displayRaceMatchupScreen",
                                         "displayRaceMatchupScreenAlt",
                                         "configureRaceSetup",
                                         "configureRaceSetup",
                                         "configureRaceSetup",
                                         "configureRaceSetup",
                                         "displayPostRaceStandings",
                                         "displayTrackRecordsScreen",
                                         "displayResultScreen"};

static u32 picture[PICTURE_HEIGHT * ROW_WORDS], spread_bits[256], seed = 1;
static u8 *game;

void scr_play_sample(scrstate_t *from, int number)
{
  (void)from;
  (void)number;
}

static u32 eight_pixels(const u8 *p)
{
  return spread_bits[p[0]] | spread_bits[p[8000]] << 1 |
         spread_bits[p[16000]] << 2 | spread_bits[p[24000]] << 3;
}

static int chance(int limit)
{
  seed = seed * 1664525 + 1013904223;
  return (seed >> 8) % limit;
}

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

/* A name with spaces at its end */
static void random_name(int *name)
{
  int i, length;

  length = 1 + chance(12);
  for (i = 0; i < 12; i++)
    name[i] = i < length ? 'A' + chance(26) : ' ';
}

static int random_digits(void)
{
  return chance(6) << 4 | chance(10);
}

static void randomise(int several)
{
  int i;

  shuffle(state->league_standings);
  shuffle(state->sorted_standings);
  for (i = 0; i < DRIVERS; i++)
  {
    state->race_wins[i]      = chance(20);
    state->fastest_laps[i]   = chance(20);
    state->races_driven[i]   = chance(30);
    state->ranking_scores[i] = chance(99);
  }
  state->additional_player_count = several ? 1 + chance(7) : 0;
  state->current_player_id       = 11;
  state->current_division        = chance(4);
  state->shown_division          = state->current_division;
  state->selected_division       = chance(4);
  state->current_player_context  = chance(2) * SUPER_LEAGUE;
  state->hole_rendering_position = chance(11);
  state->current_track_id        = chance(8);
  state->car_rotation            = chance(3);
  state->remaining_races         = chance(2);
  state->race_series_counter     = chance(4);
  state->race_count   = several ? state->additional_player_count + 1 : 6;
  state->race_outcome_flags   = chance(4) << 6;
  state->current_race_number  = chance(state->race_count);
  state->race_series_progress = state->current_race_number;
  state->race_winner          = chance(12);
  state->fastest_driver       = chance(12);
  state->driver_cars[0]       = chance(11);
  state->driver_cars[1]       = chance(11);
  state->best_lap_record_holder  = chance(2) ? 11 : 0;
  state->best_race_record_holder = chance(2) ? 11 : 0;
  for (i = several ? 11 - state->additional_player_count : 11; i < 12; i++)
    random_name(state->player_names + i * NAME_SIZE);
  random_name(state->lap_record_name);
  random_name(state->race_record_name);
  for (i = 0; i < 28; i++)
  {
    state->lap_minutes[i]    = chance(10);
    state->lap_seconds[i]    = chance(4) ? random_digits() : 0;
    state->lap_hundredths[i] = random_digits();
  }
}

/* Run a routine of the original that draws. */
static void run(const char *name, int d0, int d1, int d2)
{
  m68k_set_reg(M68K_REG_D0, d0);
  m68k_set_reg(M68K_REG_D1, d1);
  m68k_set_reg(M68K_REG_D2, d2);
  call(symbol(name));
}

/* Make a routine return at once, after an instruction or two. */
static void patch(const char *name, u32 code)
{
  put32(symbol(name), code);
}

int main(int argc, char **argv)
{
  static const int groups[6][2] = {{MENU_MAIN, 4},
                                   {MENU_LEAGUE, 4},
                                   {MENU_MODE, 2},
                                   {MENU_ADD, 2},
                                   {MENU_DIVISIONS, 4},
                                   {MENU_TRACKS, 3}};
  static u8        fresh[MEM_SIZE];
  char             path[300];
  FILE            *f;
  const int       *group;
  u32              shown;
  long             size;
  int              i, k, n, what, line, bad, failed, wrong[KINDS];

  if (argc != 2 && argc != 3)
    return 2;
  for (i = 0; i < 256; i++)
    for (k = 0; k < 8; k++)
      if (i & 0x80 >> k)
        spread_bits[i] |= 1u << k * 4;
  start("data/StuntCarRacer.slave", "data/game.decrypted");
  memcpy(mem, load(argv[1], &size), MEM_SIZE);
  game      = mem + game_base;
  game_data = load("data/game.decrypted", &size);
  maths_init(game);
  load_graphics();
  put32(symbol("saveLapRecords"), 0);
  patch("animatePaletteToTarget", 0x4e754e75);
  patch("fadeToColor", 0x4e754e75);
  patch("setupFrameBufferAddresses.wait", 0x4e754e75);
  patch("waitForFireButtonPress", 0x4e754e75);
  patch("waitForInputPress", 0x700d4e75); /* Return */
  put32(symbol("scanForInput"), 0x003c0001);
  put32(symbol("scanForInput") + 4, 0x4e754e75);
  patch("delayWithParam", 0x588f4e75); /* leave displayMenu too */
  memcpy(fresh, mem, MEM_SIZE);
  state = games;
  init_game(state);
  memset(wrong, 0, sizeof(wrong));

  for (n = 0; n < ROUNDS; n++)
  {
    what = n % KINDS;
    memcpy(mem, fresh, MEM_SIZE);
    load_state(game);
    randomise(what == POINTS || what == TIMES || what == BONUSES ||
              (what != DIVISION_TABLE && what != SEASON_END && chance(2)));
    clear_records(state);
    for (i = 0; i < 16; i++)
      if (chance(4))
      {
        k = i * NAME_SIZE + 12;
        state->lap_records[k]      = chance(9);
        state->lap_records[k + 1]  = random_digits();
        state->lap_records[k + 2]  = random_digits();
        state->race_records[k]     = chance(9);
        state->race_records[k + 1] = random_digits();
        state->race_records[k + 2] = random_digits();
      }
    state->display_flags = what == NEW_RECORDS ? 0x41 + chance(3) * 0x40 : 0xc0;
    store_state(game);
    memcpy(mem + symbol("lapRecordTable"), state->lap_records, RECORDS_SIZE);
    memcpy(mem + symbol("raceRecordTable"), state->race_records, RECORDS_SIZE);
    group         = groups[chance(6)];
    line          = chance(group[1]);
    game[0x55e30] = what == MENUS && group[0] >= MENU_MODE;
    game[0x50475] = 0;
    if (what == MENUS && group[0] >= MENU_MODE)
      game[0x50475] = group[0] == MENU_TRACKS ? 0x40 : 0x80;
    game[0x0d4cb] = what == TIMES || what == BONUSES ? 0x80 : 0;
    game[0x5047a] = what == BONUSES ? 0x80 : 0;
    run("displayMenuScreen", 0, 0, 0);
    if (what == ALL_RECORDS || what == PICTURES || what == PORTRAITS)
      patch("displayMenuScreen", 0x4e754e75); /* they end with it */
    if (what == MENUS)
      run(names[what], line, group[0], group[1] - 1);
    else
      run(names[what], line + 1, 0, 0);
    shown = be32(game + 0x5be88);

    switch (what)
    {
    case MENUS: draw_menu(state, picture, group[0], group[1], line); break;
    case PLAYER_NAME: draw_name_page(state, picture, ""); break;
    case PORTRAITS: draw_drivers(state, picture); break;
    case MATCHUP: draw_matchup(state, picture); break;
    case NEW_RECORDS: draw_new_records(state, picture); break;
    case ROUND: draw_round_result(state, picture); break;
    case DIVISION_TABLE: draw_division_table(state, picture); break;
    case POINTS: draw_players_table(state, picture, 0); break;
    case TIMES: draw_players_table(state, picture, 1); break;
    case BONUSES: draw_bonuses(state, picture); break;
    case SEASON_END: draw_changes(state, picture); break;
    case ALL_RECORDS: draw_records(state, picture); break;
    case PICTURES: draw_result_picture(picture, line); break;
    }
    bad = 0;
    for (k = 0; k < PICTURE_HEIGHT * ROW_WORDS; k++)
    {
      if (picture[k] == eight_pixels(mem + shown + k))
        continue;
      if (!bad++ && !wrong[what])
        printf("round %d %d %s: x %d y %d is %08x, want %08x\n",
               n,
               what,
               names[what],
               k % ROW_WORDS * 8,
               k / ROW_WORDS,
               picture[k],
               eight_pixels(mem + shown + k));
    }
    wrong[what] += bad != 0;
    if (argc == 3 && (n < KINDS || (bad && wrong[what] == 1)))
    {
      sprintf(path, "%s/%02d", argv[2], what);
      f = fopen(path, "wb");
      fwrite(picture, 1, sizeof(picture), f);
      for (k = 0; k < PICTURE_HEIGHT * ROW_WORDS; k++)
        picture[k] = eight_pixels(mem + shown + k);
      fwrite(picture, 1, sizeof(picture), f);
      fclose(f);
    }
  }
  failed = 0;
  for (i = 0; i < KINDS; i++)
  {
    failed += wrong[i];
    if (wrong[i])
      printf("%d %s: %d differ\n", i, names[i], wrong[i]);
  }
  printf("screens: %d of %d pages differ\n", failed, n);
  return failed != 0;
}
