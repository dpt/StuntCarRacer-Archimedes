/**
 * Panel.c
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
 * The damage bar and the instruments.
 *
 * These change rarely, so they are drawn straight into both screens.
 */

#include "StuntCarRacer/Engine/Panel.h"
#include "StuntCarRacer/Engine/Display.h"
#include "StuntCarRacer/Engine/Picture.h"
#include "StuntCarRacer/Engine/Race.h"
#include "StuntCarRacer/Engine/State.h"

/* ----------------------------------------------------------------------- */

#define EXISTING_HOLE 0x17 /* graphics; the next one is for odd places */
#define NEW_HOLE      0x19
#define UNDAMAGED     0x1b
#define HOLES         10
#define SPEED_X       96
#define SPEED_Y       174
#define SPEED_WIDTH   128
#define ICON_Y        190
#define TEXT_Y        178 /* the lap number, boost and lap time */
#define LOWER_Y       188 /* the distance and fastest lap */
#define CELL          14  /* the colour behind the text */

/**
 * Draw a character in both screens
 *
 * Draws one character, with or without the colour behind it.
 *
 * \param[in] x        Horizontal place on the screen.
 * \param[in] y        Vertical place on the screen.
 * \param[in] c        Character.
 * \param[in] is_solid Non-zero to fill the cell first.
 */
static void put_character(scrstate_t *state, int x, int y, int c, int is_solid)
{
  int i; /* screen */

  for (i = 0; i < 2; i++)
  {
    if (is_solid)
      fill_box(state->screen[i], x, y, 7, 8, CELL);
    draw_character(state->screen[i], x, y, c, 0);
  }
}

/**
 * Draw a digit in both screens
 *
 * Draws one digit on the colour of the panel.
 *
 * \param[in] x     Horizontal place on the screen.
 * \param[in] y     Vertical place on the screen.
 * \param[in] digit Digit, 0 to 9.
 */
static void put_digit(scrstate_t *state, int x, int y, int digit)
{
  put_character(state, x, y, '0' + digit, 1);
}

/**
 * Fill a box in both screens
 *
 * Fills the same box in each.
 *
 * \param[in] x      Left of the box.
 * \param[in] y      Top of the box.
 * \param[in] width  Width in pixels.
 * \param[in] height Height in pixels.
 * \param[in] colour Colour, 0 to 15.
 */
static void fill(
    scrstate_t *state, int x, int y, int width, int height, int colour)
{
  fill_box(state->screen[0], x, y, width, height, colour);
  fill_box(state->screen[1], x, y, width, height, colour);
}

/* ----------------------------------------------------------------------- */

/**
 * Read a pixel of the damage bar
 *
 * The crack looks at the bar to find where it has to go.
 *
 * \param[in] x Horizontal place on the screen.
 * \param[in] y Vertical place on the screen.
 *
 * \return      Non-zero if the pixel is not colour 0.
 */
int damage_bar_solid(scrstate_t *state, int x, int y)
{
  return state->screen[0][y * ROW_WORDS + (x >> 3)] >> (x & 7) * 4 & 15;
}

/**
 * Draw the next piece of the crack
 *
 * Draws two pixels of crack with a pixel of highlight above them. The original
 * also writes above the screen, which does not show.
 *
 * \param[in] x      Horizontal place on the screen.
 * \param[in] y      Vertical place on the screen.
 * \param[in] colour Colour of the highlight.
 */
void draw_crack(scrstate_t *state, int x, int y, int colour)
{
  /* The original writes above the screen, which does not show. */
  if (y >= 1)
    fill(state, x, y - 1, 1, 2, 0);
  else
    fill(state, x, y, 1, 1, 0);
  if (y >= 2)
    fill(state, x, y - 2, 1, 1, colour);
}

/**
 * renderDamageBarSegment: Draw a segment of the damage bar
 *
 * Each segment is 24 pixels wide, so half of them start in mid-word and need
 * the next graphic.
 *
 * \param[in] position Segment, 0 to 9.
 * \param[in] graphic  Graphic for even places.
 */
static void draw_segment(scrstate_t *state, int position, int graphic)
{
  int place; /* left of the segment, in units of 8 pixels */

  place    = position * 3 + 6;
  graphic += place & 1;
  draw_fixed(state->screen[0], graphic, (place >> 1) * 16, 0);
  draw_fixed(state->screen[1], graphic, (place >> 1) * 16, 0);
}

/**
 * Draw a hole in the damage bar
 *
 * Draws a hole in place of one segment.
 *
 * \param[in] position Segment, 0 to 9.
 * \param[in] is_new   Non-zero for a hole made in this race.
 */
void draw_hole(scrstate_t *state, int position, int is_new)
{
  draw_segment(state, position, is_new ? NEW_HOLE : EXISTING_HOLE);
}

/* ----------------------------------------------------------------------- */

/**
 * renderCarIcon: Draw the icon of a car
 *
 * Shows who leads or whose lap it is. Version 1.1 for the hard disk draws
 * these where nothing shows them.
 *
 * \param[in] icon ICON_* graphic.
 */
void draw_icon(scrstate_t *state, int icon)
{
  int x; /* horizontal place on the screen */

  x = icon >= ICON_LAP_PLAYER ? 208 : 96;
  draw_fixed(state->screen[0], icon, x, ICON_Y);
  draw_fixed(state->screen[1], icon, x, ICON_Y);
}

/**
 * Draw the number of the lap
 *
 * Draws it beside the letter L.
 *
 * \param[in] lap Lap number.
 */
void draw_lap_number(scrstate_t *state, int lap)
{
  put_digit(state, 45, TEXT_Y, lap);
}

/**
 * updateBoostFuelDisplay: Draw the amount of boost
 *
 * Draws the packed decimal level beside the letter B.
 */
void draw_fuel(scrstate_t *state)
{
  put_digit(state, 68, TEXT_Y, state->boost_fuel_level >> 4);
  put_digit(state, 76, TEXT_Y, state->boost_fuel_level & 15);
}

/**
 * renderLapTimeDisplay: Draw a lap time
 *
 * Draws the minutes, seconds and, if wanted, hundredths.
 *
 * \param[in] slot       Which of the recorded times.
 * \param[in] row        0 for the upper row, 1 for the lower.
 * \param[in] hundredths Non-zero to show the hundredths.
 */
void draw_lap_time(scrstate_t *state, int slot, int row, int hundredths)
{
  int y; /* vertical place on the screen */

  y = row & 1 ? LOWER_Y : TEXT_Y;
  put_character(state, 243, y, ':', 0);
  put_character(state, 261, y - 2, '.', 0);
  put_digit(state, 237, y, state->lap_minutes[slot] & 15);
  put_digit(state, 248, y, state->lap_seconds[slot] >> 4);
  put_digit(state, 255, y, state->lap_seconds[slot] & 15);
  put_character(state,
                266,
                y,
                hundredths ? '0' + (state->lap_hundredths[slot] >> 4) : ' ',
                1);
  put_character(state,
                273,
                y,
                hundredths ? '0' + (state->lap_hundredths[slot] & 15) : ' ',
                1);
}

/**
 * renderDistanceDisplay: Draw the distance to the opponent
 *
 * Draws the distance with a minus sign when the opponent is ahead, along with
 * the icon of the leader. Does so in one frame of four.
 */
void draw_distance(scrstate_t *state)
{
  int distance; /* distance in the units shown */

  if (state->frame_counter & 3)
    return;
  distance = state->opponent_distance & 0xffff;
  distance = W(((distance + (distance >> 2)) & 0xffff) >> 2);
  put_character(
      state, 44, LOWER_Y, NEGATIVE(state->opponent_ahead_flag) ? '-' : ' ', 1);
  put_digit(state, 52, LOWER_Y, distance / 1000);
  put_digit(state, 60, LOWER_Y, distance / 100 % 10);
  put_digit(state, 68, LOWER_Y, distance / 10 % 10);
  put_digit(state, 76, LOWER_Y, distance % 10);
  if (!state->race_completion_state)
    draw_icon(state,
              opponent_leads(state) ? ICON_LEADER_OPPONENT
                                    : ICON_LEADER_PLAYER);
}

/**
 * updateSpeedometerBar: Draw the speedometer
 *
 * Draws only the part of the bar that changes.
 */
void draw_speed(scrstate_t *state)
{
  int length; /* new length of the bar */
  int old;    /* length of the bar on the screen */

  length = W(state->car_local_velocity[Z] - 0x1100);
  if (length < 0)
    length = 0;
  length = (unsigned)length * 0xb700 >> 23;
  if (length >= SPEED_WIDTH)
    length -= SPEED_WIDTH;
  old = state->previous_speed_bar_length;
  if (length > old)
    fill(state, SPEED_X + old + 1, SPEED_Y, length - old, 2, 3);
  if (length < old)
    fill(state, SPEED_X + length + 1, SPEED_Y, old - length, 2, 0);
  state->previous_speed_bar_length = length;
}

/**
 * runMainGame: Draw the panel for a new race
 *
 * Draws the background, the damage bar with the holes that the player already
 * has and the fixed text. Combines part of runMainGame with setupDamageBar and
 * displayHUDText.
 */
void draw_panel(scrstate_t *state)
{
  int i; /* segment of the damage bar */

  draw_background(state->screen[0]);
  draw_background(state->screen[1]);
  if (state->additional_player_count)
    state->hole_rendering_position =
        state->player_hole_positions[state->current_player_id];
  for (i = HOLES - 1; i >= 0; i--)
    draw_segment(state,
                 i,
                 i < state->hole_rendering_position ? UNDAMAGED
                                                    : EXISTING_HOLE);
  put_character(state, 37, TEXT_Y, 'L', 1);
  put_character(state, 60, TEXT_Y, 'B', 1);
  draw_icon(state, ICON_LEADER_OPPONENT);
  draw_icon(state, ICON_LAP_OPPONENT);
}
