/**
 * Save.c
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
 * Save and load the league and the track records.
 *
 * The original keeps both on a disc of its own, in a format that hides them.
 * Here the host has files. Each block starts with four letters and a sum of
 * the bytes that follow, and its values are bytes in the order of get_fields().
 *
 * A file can be damaged or made by someone else, so loading checks that each
 * value is one that the game can have before it changes anything.
 */

#include <string.h>

#include "StuntCarRacer/StuntCarRacer.h"

#include "StuntCarRacer/Engine/League.h"
#include "StuntCarRacer/Engine/State.h"

/* ----------------------------------------------------------------------- */

#define MAGIC_SIZE  4
#define HEADER_SIZE 6 /* with the sum */
#define NAME_LENGTH 12
#define MOST_FIELDS 32

#define MAGIC_LEAGUE  "SCRL"
#define MAGIC_RECORDS "SCRR"

/**
 * Values that are saved.
 */
typedef struct field
{
  int *values;
  int  count;
  int  low;  /* lowest value allowed */
  int  high; /* highest value allowed */
} field_t;

/* ----------------------------------------------------------------------- */

/**
 * List the values that are saved
 *
 * Saving and loading both use this list, so they always agree.
 *
 * \param[out] fields MOST_FIELDS entries for the list.
 *
 * \return            Number of fields.
 */
static int get_fields(scrstate_t *state, field_t *fields)
{
  field_t *f; /* next entry */
  int      i; /* driver */

  f = fields;
#define ADD(FIRST, COUNT, LOW_VALUE, HIGH_VALUE)                               \
  f->values = (FIRST);                                                         \
  f->count  = (COUNT);                                                         \
  f->low    = (LOW_VALUE);                                                     \
  f->high   = (HIGH_VALUE);                                                    \
  f++

  ADD(state->league_standings, DRIVERS, 0, DRIVERS - 1);
  ADD(state->sorted_standings, DRIVERS, 0, DRIVERS - 1);
  ADD(state->race_wins, DRIVERS, 0, 255);
  ADD(state->fastest_laps, DRIVERS, 0, 255);
  ADD(state->races_driven, DRIVERS, 0, 255);
  ADD(state->ranking_scores, DRIVERS, 0, 255);
  ADD(state->ai_skill_levels, DRIVERS, 0, 255);
  ADD(state->player_hole_positions, DRIVERS, 0, FIRST_HOLE);
  ADD(&state->hole_rendering_position, 1, 0, FIRST_HOLE);
  ADD(&state->current_division, 1, 0, DIVISIONS - 1);
  ADD(&state->current_player_context, 1, 0, SUPER_LEAGUE);
  ADD(&state->additional_player_count, 1, 0, 7);
  ADD(&state->race_series_counter, 1, 0, SEASON_SERIES - 1);
  ADD(&state->car_rotation, 1, 0, 2);
  ADD(state->driver_cars, 2, 0, DRIVERS - 1);
  for (i = 0; i < DRIVERS; i++)
  {
    ADD(state->player_names + i * NAME_SIZE, NAME_LENGTH, ' ', '~');
  }
#undef ADD

  return f - fields;
}

/**
 * Add up the bytes of a block
 *
 * Multiplies as it goes, so that the order matters too.
 *
 * \param[in] block Block.
 * \param[in] size  Its size in bytes.
 *
 * \return          Sum of all but the header, 16 bits.
 */
static int add_up(const u8 *block, int size)
{
  u32 sum; /* sum so far */
  int i;   /* byte */

  sum = 1;
  for (i = HEADER_SIZE; i < size; i++)
    sum = sum * 31 + block[i];
  return (sum ^ sum >> 16) & 0xffff;
}

/**
 * Write the header of a block
 *
 * Call this when the rest of the block is complete.
 *
 * \param[in,out] block Block.
 * \param[in]     size  Its size in bytes.
 * \param[in]     magic Four letters for it.
 */
static void seal(u8 *block, int size, const char *magic)
{
  int sum; /* sum of the bytes */

  memcpy(block, magic, MAGIC_SIZE);
  sum                   = add_up(block, size);
  block[MAGIC_SIZE]     = sum >> 8;
  block[MAGIC_SIZE + 1] = LOW(sum);
}

/**
 * Check the header of a block
 *
 * This finds damage, but not values made to deceive.
 *
 * \param[in] block Block.
 * \param[in] size  Its size in bytes.
 * \param[in] magic Four letters that it must have.
 *
 * \return          Non-zero if it is good.
 */
static int is_sealed(const u8 *block, int size, const char *magic)
{
  return memcmp(block, magic, MAGIC_SIZE) == 0 &&
         (block[MAGIC_SIZE] << 8 | block[MAGIC_SIZE + 1]) ==
             add_up(block, size);
}

/**
 * Check that an order has every driver
 *
 * The values must be less than DRIVERS.
 *
 * \param[in] order DRIVERS bytes.
 *
 * \return          Non-zero if each driver is there once.
 */
static int has_all_drivers(const u8 *order)
{
  int seen; /* a bit for each driver */
  int i;    /* place */

  seen = 0;
  for (i = 0; i < DRIVERS; i++)
    seen |= 1 << order[i];
  return seen == (1 << DRIVERS) - 1;
}

/* ----------------------------------------------------------------------- */

/**
 * Save the league
 *
 * The main menu is the only way here, so no race is under way.
 *
 * \param[out] block SCR_SAVE_SIZE bytes for the file.
 */
void scr_save(const scrstate_t *state, u8 *block)
{
  field_t fields[MOST_FIELDS]; /* what to save */
  int     count;               /* number of them */
  u8     *p;                   /* next byte */
  int     i;                   /* field */
  int     j;                   /* value */

  /* The list is for loading too, hence the cast. Nothing is changed here. */
  count = get_fields((scrstate_t *)state, fields);
  memset(block, 0, SCR_SAVE_SIZE);
  p = block + HEADER_SIZE;
  for (i = 0; i < count; i++)
    for (j = 0; j < fields[i].count; j++)
      *p++ = fields[i].values[j];
  seal(block, SCR_SAVE_SIZE, MAGIC_LEAGUE);
}

/**
 * Load a league
 *
 * Changes nothing if the block is not good.
 *
 * \param[in] block SCR_SAVE_SIZE bytes from a file.
 *
 * \return          Non-zero if it was loaded.
 */
int scr_load(scrstate_t *state, const u8 *block)
{
  field_t   fields[MOST_FIELDS]; /* what to load */
  int       count;               /* number of them */
  const u8 *p;                   /* next byte */
  int       i;                   /* field */
  int       j;                   /* value */

  if (!is_sealed(block, SCR_SAVE_SIZE, MAGIC_LEAGUE))
    return 0;
  count = get_fields(state, fields);
  p     = block + HEADER_SIZE;
  for (i = 0; i < count; i++)
    for (j = 0; j < fields[i].count; j++, p++)
    {
      if (*p < fields[i].low || *p > fields[i].high)
        return 0;
      if (fields[i].values == &state->current_player_context && *p != 0 &&
          *p != SUPER_LEAGUE)
        return 0;
    }
  /* The two orders are first. */
  if (!has_all_drivers(block + HEADER_SIZE) ||
      !has_all_drivers(block + HEADER_SIZE + DRIVERS))
    return 0;

  p = block + HEADER_SIZE;
  for (i = 0; i < count; i++)
    for (j = 0; j < fields[i].count; j++)
      fields[i].values[j] = *p++;
  state->current_race_number = 0;
  keep_season(state);
  return 1;
}

/**
 * Save the track records
 *
 * They belong to the computer, not to a league.
 *
 * \param[out] block SCR_RECORDS_SIZE bytes for the file.
 */
void scr_save_records(const scrstate_t *state, u8 *block)
{
  memcpy(block + HEADER_SIZE, state->lap_records, RECORDS_SIZE);
  memcpy(block + HEADER_SIZE + RECORDS_SIZE, state->race_records, RECORDS_SIZE);
  seal(block, SCR_RECORDS_SIZE, MAGIC_RECORDS);
}

/**
 * Load the track records
 *
 * Changes nothing if they are not good.
 *
 * \param[in] block SCR_RECORDS_SIZE bytes from a file.
 *
 * \return          Non-zero if they were loaded.
 */
int scr_load_records(scrstate_t *state, const u8 *block)
{
  int i;      /* byte */
  int c;      /* its value */
  int is_bad; /* the byte cannot be in a record */

  if (!is_sealed(block, SCR_RECORDS_SIZE, MAGIC_RECORDS))
    return 0;
  for (i = 0; i < RECORDS_SIZE * 2; i++)
  {
    c = block[HEADER_SIZE + i];
    switch (i % NAME_SIZE)
    {
    default:
      is_bad = c < ' ' || c > '~';
      break;
    case NAME_LENGTH:
      is_bad = c > 9;
      break;
    case NAME_LENGTH + 1:
    case NAME_LENGTH + 2:
      is_bad = c >> 4 > 9 || (c & 15) > 9;
      break;
    case NAME_LENGTH + 3:
      is_bad = 0;
      break;
    }
    if (is_bad)
      return 0;
  }
  memcpy(state->lap_records, block + HEADER_SIZE, RECORDS_SIZE);
  memcpy(state->race_records, block + HEADER_SIZE + RECORDS_SIZE, RECORDS_SIZE);
  return 1;
}
