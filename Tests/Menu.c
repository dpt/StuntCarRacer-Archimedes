/**
 * Menu.c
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
 * Play the front end without the original: whole seasons for one and for
 * several players, saving, loading damaged files and random events.
 *
 * Usage: test-menu
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "StuntCarRacer/StuntCarRacer.h"
#include "StuntCarRacer/Engine/League.h"
#include "StuntCarRacer/Engine/State.h"

#define CHECK(X) check((X) != 0, #X, __LINE__)

static u8          data[SCR_DATA_SIZE];
static u32         screens[2][SCR_HEIGHT * SCR_ROW_WORDS];
static scrstate_t *state;
static int         races; /* races run */

void scr_play_sample(scrstate_t *from, int number)
{
  (void)from;
  (void)number;
}

static void check(int is_good, const char *what, int line)
{
  if (is_good)
    return;
  printf("menu: line %d: %s is false\n", line, what);
  exit(1);
}

/* Start a race. Win it, or else leave it early, which loses it. */
static int race(int is_won)
{
  scr_prepare_track(state);
  scr_start_race(state);
  scr_race_tick(state);
  scr_race_picture(state, 1);
  if (is_won)
  {
    state->race_completion_state = 0x80;
    state->race_outcome_flags    = 0x40;
  }
  scr_end_race(state);
  CHECK((state->race_outcome_flags & 0x80) == (is_won ? 0 : 0x80));
  races++;
  return scr_menu(state, SCR_MENU_RACED);
}

static void type_name(const char *name)
{
  while (*name)
    scr_menu(state, *name++);
  scr_menu(state, SCR_MENU_RETURN);
}

/* Start a career and go to the main menu. */
static void start(int players)
{
  int i;

  CHECK(scr_menu_start(state) == SCR_MENU_FADE);
  if (players > 1)
    scr_menu(state, SCR_MENU_DOWN);
  scr_menu(state, SCR_MENU_FIRE);
  for (i = 0; i < players; i++)
  {
    type_name(i ? " Ann" : "");
    if (players > 1 && i < 7)
    {
      scr_menu(state, i + 1 < players ? '1' : '2');
      scr_menu(state, ' ');
    }
  }
  CHECK(state->additional_player_count == players - 1);
  CHECK(state->player_names[11 * NAME_SIZE] == 'P');
  if (players > 1)
    CHECK(state->player_names[10 * NAME_SIZE] == 'A');
  CHECK(scr_menu(state, ' ')); /* drivers */
}

/* Choose the league season and play until the main menu comes back. */
static void season(int is_won)
{
  int answer, events, main_page;

  main_page = state->menu.page;
  scr_menu(state, '3');
  answer = scr_menu(state, ' ');
  for (events = 0; state->menu.page != main_page; events++)
  {
    CHECK(events < 500);
    answer = answer == SCR_MENU_RACE ? race(is_won) : scr_menu(state, ' ');
    CHECK(answer != SCR_MENU_WAIT);
  }
}

static void test_seasons(void)
{
  int i;

  start(1);
  for (i = 0; i < 4; i++)
  {
    CHECK(state->current_division == i && !state->current_player_context);
    races = 0;
    season(1);
    CHECK(races == 4);
  }
  CHECK(state->current_player_context == SUPER_LEAGUE);

  start(1);
  season(0);
  CHECK(state->current_division == 0);

  for (i = 2; i <= 8; i += 3)
  {
    start(i);
    races = 0;
    season(1);
    season(0);
    CHECK(races == i * 4);
    CHECK(state->race_series_counter == 2);
    season(1);
    season(1);
    CHECK(state->race_series_counter == 0);
  }
}

static void test_files(void)
{
  static u8  block[SCR_SAVE_SIZE], again[SCR_SAVE_SIZE];
  static u8  records[SCR_RECORDS_SIZE];
  scrstate_t before;
  int        i;

  start(1);
  season(1);
  scr_save(state, block);
  scr_save_records(state, records);
  CHECK(scr_load_records(state, records));
  start(3);
  season(1);
  CHECK(scr_load(state, block));
  CHECK(state->current_division == 1 && !state->additional_player_count);
  scr_save(state, again);
  CHECK(!memcmp(block, again, sizeof(block)));

  memcpy(&before, state, sizeof(before));
  for (i = 0; i < SCR_SAVE_SIZE; i++)
  {
    block[i] ^= 0x40;
    CHECK(!scr_load(state, block));
    block[i] ^= 0x40;
  }
  for (i = 0; i < SCR_RECORDS_SIZE; i++)
  {
    records[i] ^= 0x80;
    CHECK(!scr_load_records(state, records));
    records[i] ^= 0x80;
  }
  /* A good sum does not make the values good. */
  state->current_division = 4;
  scr_save(state, again);
  state->current_division = before.current_division;
  CHECK(!scr_load(state, again));
  state->league_standings[0] = state->league_standings[1];
  scr_save(state, again);
  state->league_standings[0] = before.league_standings[0];
  CHECK(!scr_load(state, again));
  CHECK(!memcmp(&before, state, sizeof(before)));

  /* The file page */
  scr_menu(state, '4');
  scr_menu(state, ' ');
  scr_menu(state, '2');
  scr_menu(state, ' ');
  scr_menu(state, 'a');
  scr_menu(state, '.');
  scr_menu(state, '7');
  CHECK(scr_menu(state, SCR_MENU_RETURN) == SCR_MENU_SAVE);
  CHECK(!strcmp(scr_menu_file_name(state), "A7"));
  CHECK(scr_menu(state, SCR_MENU_FAILED) == SCR_MENU_SHOW);
  CHECK(scr_menu(state, ' ') == SCR_MENU_SHOW);
}

static void test_fade(void)
{
  static const int palettes[] = {0x15532, 0x27376, 0x224d0};
  u16              palette[16];
  int              i, j, steps;

  memset(palette, 0, sizeof(palette));
  for (i = 0; i < 6; i++)
  {
    for (steps = 0; scr_fade(palette, palettes[i / 2], !(i & 1)); steps++)
      CHECK(steps < 8);
    for (j = 0; j < 16; j++)
      CHECK(palette[j] ==
            (data[palettes[i / 2] + (i & 1) * j * 2] << 8 |
             data[palettes[i / 2] + (i & 1) * j * 2 + 1]));
  }
}

static void test_random(void)
{
  static const int keys[] = {' ', 13, 8, '1', '2', '3', '4', 'a', 'Z', 0x100,
                             0x101, 0x102, 0x103, 0x104, 0x105, ' ', ' '};
  static u8        block[SCR_SAVE_SIZE];
  u32              seed;
  int              i, answer;

  seed   = 1;
  answer = scr_menu_start(state);
  for (i = 0; i < 20000; i++)
  {
    seed = seed * 1664525 + 1013904223;
    if (i % 4000 == 3999)
      answer = scr_menu_start(state);
    else if (answer == SCR_MENU_RACE)
      answer = race(seed >> 12 & 1);
    else if (answer == SCR_MENU_SAVE)
    {
      scr_save(state, block);
      answer = scr_menu(state, SCR_MENU_DONE);
    }
    else if (answer == SCR_MENU_LOAD)
      answer = scr_menu(
          state, scr_load(state, block) ? SCR_MENU_DONE : SCR_MENU_FAILED);
    else
      answer = scr_menu(state, keys[(seed >> 8) % NELEMS(keys)]);
  }
}

int main(void)
{
  FILE *file;

  file = fopen("data/game.decrypted", "rb");
  CHECK(file && fread(data, 1, sizeof(data), file) == sizeof(data));
  fclose(file);
  state = scr_create(data, 12345, screens[0], screens[1]);
  CHECK(state);
  test_seasons();
  test_files();
  test_fade();
  test_random();
  scr_destroy(state);
  puts("menu: seasons, files, fades and random events are good");
  return 0;
}
