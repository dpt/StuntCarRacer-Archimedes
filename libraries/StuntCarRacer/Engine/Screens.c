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
 * The pages between races: menus, tables, portraits and pictures.
 *
 * The original changes its pages a part at a time and waits inside them. Here
 * each routine draws a whole page, and Menu.c decides when.
 *
 * The texts are the original's own. They end with $FF, and $1F in one is
 * followed by a column and a row. Columns are a character wide and rows are
 * eight pixels high.
 */

#include "StuntCarRacer/Engine/League.h"
#include "StuntCarRacer/Engine/Picture.h"
#include "StuntCarRacer/Engine/Race.h"
#include "StuntCarRacer/Engine/Screens.h"
#include "StuntCarRacer/Engine/State.h"

/* ----------------------------------------------------------------------- */

/* Offsets in the game data. */
#define MENU_IMAGE       0x15552
#define DRIVERS_IMAGE    0x27396
#define RECORDS_IMAGE    0x224f0
#define ITEM_ROWS        0x563f4 /* lbL0563F4 */
#define BUTTONS          0x5651a /* lbL05651A */
#define MENU_STRINGS     0x4d5d0 /* menuStringOffsetTable */
#define TRACK_IDS        0x561c2 /* trackIDLookupTable */
#define TRACK_NAMES      0x106aa
#define TRACK_LETTERS    0x516e0 /* trackAbbreviationCodes1 */
#define NAME_COLUMNS     0x52b9a /* trackDisplayYOffsets */
#define FACES            0x4a420 /* lbW04A420 */
#define PLACES           0x4a3a4 /* lbW04A3A4 */
#define SHIRTS           0x4a4bc /* lbL04A4BC */
#define FACE_SHAPE       0x4a4d6 /* playerGraphicsMask */
#define BONUS_ROWS       0x50464 /* divisionRowPositions */
#define BONUS_TABLE_ROWS 0x5046c /* trackColumnOffsets */

/* Texts */
#define TEXT_STRINGS  0x4bf9a /* textStringTable */
#define TO_SUPER      (TEXT_STRINGS + 0xa7)
#define SUPER         (TEXT_STRINGS + 0xbb)
#define EXCELLENT     (TEXT_STRINGS + 0xce)
#define FILE_NAME     (TEXT_STRINGS + 0x94)
#define MENU_TEXTS    0x5047f /* menuTextStrings */
#define SELECT        (MENU_TEXTS + 0x00)
#define SUPER_SUFFIX  (MENU_TEXTS + 0x63)
#define PLURAL        (MENU_TEXTS + 0x6f)
#define TRACK         (MENU_TEXTS + 0x93)
#define CHAMPIONSHIP  (MENU_TEXTS + 0xa0)
#define NEW_RECORD    (MENU_TEXTS + 0xe3)
#define LEAGUE_TEXTS  0x55c54 /* leagueTextTable */
#define DIVISION      (LEAGUE_TEXTS + 0x00)
#define RACE          (LEAGUE_TEXTS + 0x0d)
#define THE           (LEAGUE_TEXTS + 0x23)
#define VERSUS        (LEAGUE_TEXTS + 0x28)
#define RESULT        (LEAGUE_TEXTS + 0x60)
#define RESULTS_TABLE (LEAGUE_TEXTS + 0x86)
#define PROMOTION     (LEAGUE_TEXTS + 0xb7)
#define RELEGATION    (LEAGUE_TEXTS + 0xc7)
#define CHANGES       (LEAGUE_TEXTS + 0xd7)
#define NAME          (LEAGUE_TEXTS + 0xe0)
#define TWO_POINTS    (LEAGUE_TEXTS + 0xe9)
#define ONE_POINT     (LEAGUE_TEXTS + 0xef)
#define OF            (LEAGUE_TEXTS + 0xf4)
#define RACE_TEXTS    0x50592 /* raceResultsText */
#define BONUS_POINTS  (RACE_TEXTS + 0x00)
#define FINAL_SEASON  (RACE_TEXTS + 0x13)
#define RACE_TIME     (RACE_TEXTS + 0x23)
#define BEST_LAP_TEXT (RACE_TEXTS + 0x2f)
#define SUPER_RECORDS (RACE_TEXTS + 0x4b)
#define RECORDS_TITLE (RACE_TEXTS + 0x5b)
#define TIMES_TITLE   (RACE_TEXTS + 0x8c)
#define TABLE_TEXTS   0x4aa5e /* leagueStatisticsTextTable */
#define BIG_VERSUS    (TABLE_TEXTS + 0x00)
#define WINNER        (TABLE_TEXTS + 0x05)
#define RACED         (TABLE_TEXTS + 0x25)
#define WINS          (TABLE_TEXTS + 0x2e)
#define LAPS_WON      (TABLE_TEXTS + 0x37)
#define POINTS        (TABLE_TEXTS + 0x40)
#define PLACINGS      (TABLE_TEXTS + 0x49)
#define FILE_TEXTS    0x53ece /* saveLoadMenuText */
#define LOAD_GAME     (FILE_TEXTS + 0x00)
#define SAVE_GAME     (FILE_TEXTS + 0x16)
#define DISC_ERROR    (FILE_TEXTS + 0x5d)
#define BAD_DATA      (FILE_TEXTS + 0x68)

#define PLACE_CODE  0x1f /* a column and a row follow */
#define PLACE_BYTES 3

/* Kinds of button */
#define BUTTON_CONFIRMED 0
#define BUTTON_SELECTED  1
#define BUTTON_PLAIN     2
#define BUTTON_RECORDS   4

/* Rows of buttons, as entries in ITEM_ROWS */
#define ITEM_MIDDLE     1
#define ITEM_RECORDS    3
#define ITEM_NEW_RECORD 0x10
#define ITEM_ROUND      0x11

#define TABLE_ROW 0x10 /* of several players' table */

/* Places of the portraits, as entries in PLACES */
#define PLACE_MATCHUP 0x0c
#define PLACE_ROUND   0x0e
#define PLACE_TABLE   0x10
#define PLACE_DRIVERS 0x13

#define IMAGE_ROW    160 /* bytes */
#define GROUPS       20  /* of 16 pixels across the screen */
#define FACE_GROUPS  5
#define FACE_ROWS    55
#define YOUR_FACE    11 /* driver whose portrait has the player's name */
#define SHOWN_NAME   12 /* characters */
#define BUTTON_LEFT  5  /* column of the text in a button */
#define BUTTON_SHIFT 4  /* rows that the text in a button is lowered by */

/* Colours of text */
#define INK_DARK   0
#define INK_LIGHT  1
#define INK_HEADER 15

/**
 * Where and how the next character is drawn.
 */
typedef struct pen
{
  u32 *screen; /* where to draw */
  int  column;
  int  row;
  int  base;   /* pixels below the row, for the whole page */
  int  drop;   /* more pixels below it */
  int  indent; /* pixels to the right of the column */
  int  colour;
} pen_t;

/* ----------------------------------------------------------------------- */

/**
 * setTextPosition: Move the pen
 *
 * The next character goes there.
 *
 * \param[in,out] pen    Pen.
 * \param[in]     column Column.
 * \param[in]     row    Row.
 */
static void move_to(pen_t *pen, int column, int row)
{
  pen->column = column;
  pen->row    = row;
}

/**
 * renderCharacter: Write a character
 *
 * Moves the pen to the next column.
 *
 * \param[in,out] pen Pen.
 * \param[in]     c   Character.
 */
static void put(pen_t *pen, int c)
{
  draw_character(pen->screen,
                 pen->column * CHARACTER_WIDTH + pen->indent,
                 pen->row * 8 + pen->base + pen->drop,
                 c,
                 pen->colour);
  pen->column++;
}

/**
 * renderLeagueText: Write one of the original's texts
 *
 * Includes the routines that do the same with its other tables.
 *
 * \param[in,out] pen  Pen.
 * \param[in]     text Offset of the text in the game data.
 */
static void put_text(pen_t *pen, int text)
{
  const u8 *p; /* next character */

  for (p = game_data + text; *p != TEXT_END; p++)
    if (*p == PLACE_CODE)
    {
      move_to(pen, p[1], p[2]);
      p += 2;
    }
    else
      put(pen, *p);
}

/**
 * renderTrackName: Write characters from the data
 *
 * These have no end code, so the caller gives their number.
 *
 * \param[in,out] pen   Pen.
 * \param[in]     text  Offset of the first in the game data.
 * \param[in]     count Number of characters.
 */
static void put_part(pen_t *pen, int text, int count)
{
  for (; count > 0; count--)
    put(pen, game_data[text++]);
}

/**
 * Write characters held in ints
 *
 * The names in the game state are like this.
 *
 * \param[in,out] pen   Pen.
 * \param[in]     text  First character.
 * \param[in]     count Number of characters.
 */
static void put_values(pen_t *pen, const int *text, int count)
{
  for (; count > 0; count--)
    put(pen, *text++);
}

/**
 * Write what the player has typed
 *
 * This is an ordinary C string.
 *
 * \param[in,out] pen  Pen.
 * \param[in]     text Text, which a zero ends.
 */
static void put_string(pen_t *pen, const char *text)
{
  while (*text)
    put(pen, *text++);
}

/**
 * renderPlayerName: Write the name of a driver
 *
 * Puts a space before it.
 *
 * \param[in]     state  Game state.
 * \param[in,out] pen    Pen.
 * \param[in]     driver Driver.
 */
static void put_name(const scrstate_t *state, pen_t *pen, int driver)
{
  put(pen, ' ');
  put_values(pen, state->player_names + driver * NAME_SIZE, SHOWN_NAME);
}

/**
 * renderDecimal: Write a number in two columns
 *
 * Writes a space in place of a leading zero.
 *
 * \param[in,out] pen   Pen.
 * \param[in]     value Number, of which two digits are written.
 */
static void put_number(pen_t *pen, int value)
{
  put(pen, value < 10 ? ' ' : '0' + value / 10 % 10);
  put(pen, '0' + value % 10);
}

/**
 * renderDecimalCompact: Write a number in one or two columns
 *
 * Writes no space before a single digit.
 *
 * \param[in,out] pen   Pen.
 * \param[in]     value Number.
 */
static void put_short_number(pen_t *pen, int value)
{
  if (value < 10)
    put(pen, '0' + value);
  else
    put_number(pen, value);
}

/**
 * renderBCDDigitPair: Write two digits
 *
 * Keeps a leading zero.
 *
 * \param[in,out] pen   Pen.
 * \param[in]     value Packed decimal.
 */
static void put_digits(pen_t *pen, int value)
{
  put(pen, '0' + (value >> 4));
  put(pen, '0' + (value & 15));
}

/**
 * renderLapTime: Write a time
 *
 * Writes a line if there is no time.
 *
 * \param[in,out] pen        Pen.
 * \param[in]     minutes    Minutes, 9 if there is no time.
 * \param[in]     seconds    Seconds, packed decimal.
 * \param[in]     hundredths Hundredths, packed decimal.
 */
static void put_time(pen_t *pen, int minutes, int seconds, int hundredths)
{
  int i; /* character */

  if (minutes >= 9 || (minutes | seconds) == 0)
  {
    for (i = 0; i < 7; i++)
      put(pen, '-');
    return;
  }
  put(pen, '0' + minutes);
  put(pen, ':');
  put_digits(pen, seconds);
  put(pen, '.');
  put_digits(pen, hundredths);
}

/**
 * renderLapTime: Write a recorded time
 *
 * Takes it from the times of the race.
 *
 * \param[in]     state Game state.
 * \param[in,out] pen   Pen.
 * \param[in]     slot  Slot of the time; see Race.h.
 */
static void put_slot(const scrstate_t *state, pen_t *pen, int slot)
{
  put_time(pen,
           state->lap_minutes[slot],
           state->lap_seconds[slot],
           state->lap_hundredths[slot]);
}

/* ----------------------------------------------------------------------- */

/**
 * renderMenuCursorAndAdvanceMultiSegment: Draw a button
 *
 * The button is a part of the menu's image, and can be made higher by drawing
 * the rest of it again. Leaves the pen ready to write in it.
 *
 * \param[in,out] pen  Pen.
 * \param[in]     row  Row of its text.
 * \param[in]     kind BUTTON_* kind.
 * \param[in]     rows Rows of text in it.
 */
static void draw_button(pen_t *pen, int row, int kind, int rows)
{
  const u8 *p;    /* entry in the table, then the button in the image */
  int       y;    /* top, then top of the next part */
  int       part; /* part below the first */

  p = game_data + BUTTONS + kind * 4;
  p = game_data + MENU_IMAGE - 0x500 + (p[2] << 8 | p[3]);
  y = row * 8 - 9;
  draw_image(pen->screen, 32, y, p, 14, 17);
  for (part = 1; part < rows; part++)
    draw_image(pen->screen, 32, y + part * 8 + 1, p + IMAGE_ROW, 14, 16);
  move_to(pen, BUTTON_LEFT, row);
  pen->drop   = BUTTON_SHIFT;
  pen->colour = INK_DARK;
}

/**
 * Draw a button in a fixed place
 *
 * The button is one row high.
 *
 * \param[in,out] pen  Pen.
 * \param[in]     item Entry in ITEM_ROWS.
 * \param[in]     kind BUTTON_* kind.
 */
static void draw_item(pen_t *pen, int item, int kind)
{
  draw_button(pen, game_data[ITEM_ROWS + item], kind, 1);
}

/**
 * drawScreenFrame: Start a page of the menu
 *
 * Draws the menu's image with an empty panel.
 *
 * \param[out] pen    Pen.
 * \param[out] screen Screen to draw in.
 */
static void start_page(pen_t *pen, u32 *screen)
{
  draw_image(screen, 0, 0, game_data + MENU_IMAGE, GROUPS, PICTURE_HEIGHT);
  fill_box(screen, 64, 65, 192, 2, 3);
  fill_box(screen, 32, 67, 224, 125, 3);
  pen->screen = screen;
  pen->base   = -8;
  pen->drop   = 0;
  pen->indent = 0;
  pen->colour = INK_LIGHT;
}

/**
 * renderDivisionBackgroundAndHeader: Start a page with a heading
 *
 * The heading is the division, or the championship when there are several
 * players. Also makes shown_division the player's own.
 *
 * \param[out] pen    Pen.
 * \param[out] screen Screen to draw in.
 */
static void start_league_page(scrstate_t *state, pen_t *pen, u32 *screen)
{
  start_page(pen, screen);
  state->shown_division = state->current_division;
  pen->colour           = INK_HEADER;
  if (state->additional_player_count)
  {
    put_text(pen, CHAMPIONSHIP);
    return;
  }
  put_text(pen, state->current_player_context ? SUPER : DIVISION);
  put(pen, '4' - state->shown_division);
  pen->colour = INK_LIGHT;
}

/**
 * renderTrackInfoDisplay: Write the name of the track
 *
 * Centres it, and marks the super league if there are several players.
 *
 * \param[in]     state Game state.
 * \param[in,out] pen   Pen.
 * \param[in]     row   Row to write it in.
 */
static void put_track(const scrstate_t *state, pen_t *pen, int row)
{
  int is_super; /* several players are in the super league */

  is_super = state->additional_player_count && state->current_player_context;
  move_to(pen,
          game_data[NAME_COLUMNS + state->current_track_id] - 6 -
              (is_super ? 2 : 0),
          row);
  pen->colour = INK_HEADER;
  put_text(pen, TRACK);
  put_part(pen, TRACK_NAMES + state->current_track_id * NAME_SIZE, 15);
  if (is_super)
  {
    move_to(pen, 0x21, row);
    put_text(pen, SUPER_SUFFIX);
  }
}

/**
 * displayRecordAchievements: Draw the records of the track
 *
 * Draws only those that display_flags asks for.
 *
 * \param[in]     state Game state.
 * \param[in,out] pen   Pen.
 * \param[in]     item  Entry in ITEM_ROWS.
 * \param[in]     kind  BUTTON_* kind.
 */
static void put_records(const scrstate_t *state, pen_t *pen, int item, int kind)
{
  int row; /* row of the first */

  row = game_data[ITEM_ROWS + item];
  draw_button(pen, row, kind, 2);
  if (state->display_flags & 0x80)
  {
    put_text(pen, RACE_TIME);
    put_values(pen, state->race_record_name, SHOWN_NAME);
    put(pen, ' ');
    put_slot(state, pen, RACE_RECORD);
  }
  if (state->display_flags & 0x40)
  {
    move_to(pen, BUTTON_LEFT, row + 1);
    put_text(pen, BEST_LAP_TEXT);
    put_values(pen, state->lap_record_name, SHOWN_NAME);
    put(pen, ' ');
    put_slot(state, pen, LAP_RECORD);
  }
}

/**
 * displaySeriesProgressIndicator: Write which race of the series this is
 *
 * Several players drive each series twice, so it has double the races.
 *
 * \param[in]     state Game state.
 * \param[in,out] pen   Pen.
 * \param[in]     row   Row to write it in.
 */
static void put_progress(const scrstate_t *state, pen_t *pen, int row)
{
  pen->colour = INK_LIGHT;
  move_to(pen, game_data[RACE + 1], row);
  put_text(pen, RACE + PLACE_BYTES);
  put_short_number(pen, state->race_series_progress + 1);
  put_text(pen, OF);
  put_short_number(pen,
                   state->additional_player_count ? state->race_count * 2
                                                  : state->race_count);
}

/* ----------------------------------------------------------------------- */

/**
 * displayPlayerName: Write the player's name under a portrait
 *
 * Centres it.
 *
 * \param[in]     state  Game state.
 * \param[in,out] screen Screen to draw in.
 * \param[in]     x      Left of the space for it.
 * \param[in]     y      Top of it.
 * \param[in]     driver Driver.
 */
static void put_small_name(
    const scrstate_t *state, u32 *screen, int x, int y, int driver)
{
  const int *name;   /* name */
  int        length; /* its length without the spaces at the end */
  int        i;      /* character */

  name = state->player_names + driver * NAME_SIZE;
  for (length = SHOWN_NAME; length > 0; length--)
    if (name[length - 1] != ' ')
      break;
  x += (SHOWN_NAME - length) / 2 * 6;
  for (i = 0; i < length; i++)
    draw_small_character(screen, x + i * 6, y, name[i], INK_LIGHT);
}

/**
 * renderPlayerDisplay: Draw the portrait of a driver
 *
 * Several players share one face, with their own shirts and names.
 *
 * \param[in]     state  Game state.
 * \param[in,out] screen Screen to draw in.
 * \param[in]     driver Driver.
 * \param[in]     place  Entry in PLACES.
 * \param[in]     shift  Pixels to move it to the right, less than 16. If this
 *                       is not 0, the two columns at each side are left out.
 */
static void draw_face(
    const scrstate_t *state, u32 *screen, int driver, int place, int shift)
{
  u32       pixels[FACE_GROUPS * 2]; /* a row of the portrait */
  int       face;                    /* driver whose portrait it is */
  const u8 *p;                       /* entry in the table */
  const u8 *from;                    /* portrait */
  int       offset;                  /* of the place, in bytes of a plane */
  int       x;                       /* left */
  int       y;                       /* top */
  int       row;                     /* row */
  int       i;                       /* word of the row */
  u32       mask;                    /* pixels of it to draw */
  u32      *to;                      /* word of the screen */

  face = driver;
  if (state->additional_player_count)
    face = driver == state->current_player_id ? YOUR_FACE
                                              : state->driver_cars[driver & 1];
  p      = game_data + PLACES + game_data[FACES + face] * 4;
  from   = game_data + DRIVERS_IMAGE + (p[2] << 8 | p[3]);
  p      = game_data + PLACES + place * 4;
  offset = p[2] << 8 | p[3];
  x      = offset % 40 * 8;
  y      = offset / 40;

  if (shift == 0)
  {
    draw_image(screen, x, y, from, FACE_GROUPS, FACE_ROWS);
    if (state->additional_player_count && face == YOUR_FACE)
      colour_round(screen,
                   x,
                   y,
                   game_data + FACE_SHAPE,
                   FACE_GROUPS * 2,
                   FACE_ROWS,
                   game_data[SHIRTS + driver]);
  }
  else
    for (row = 0; row < FACE_ROWS; row++)
    {
      draw_image(pixels, 0, 0, from + row * IMAGE_ROW, FACE_GROUPS, 1);
      to = screen + (y + row) * ROW_WORDS + ((x + shift) >> 3);
      for (i = 0; i < FACE_GROUPS * 2; i++, to++)
      {
        mask = i == 0                     ? 0xffffff00
               : i == FACE_GROUPS * 2 - 1 ? 0x00ffffff
                                          : 0xffffffff;
        to[0] ^=
            (to[0] ^ pixels[i] << (shift & 7) * 4) & mask << (shift & 7) * 4;
        /* The original shows only the panel, which ends at 256. */
        if ((shift & 7) && ((x + shift) >> 3) + i + 1 < 256 / 8)
          to[1] ^= (to[1] ^ pixels[i] >> (8 - (shift & 7)) * 4) &
                   mask >> (8 - (shift & 7)) * 4;
      }
    }
  if (face == YOUR_FACE)
    put_small_name(state, screen, x + shift + 3, y + 44, driver);
}

/* ----------------------------------------------------------------------- */

/**
 * displayMenu: Draw a menu
 *
 * Highlights the selected line.
 *
 * \param[out] screen   Screen to draw in.
 * \param[in]  group    MENU_* group of lines.
 * \param[in]  count    Number of lines.
 * \param[in]  selected Selected line.
 */
void draw_menu(
    scrstate_t *state, u32 *screen, int group, int count, int selected)
{
  pen_t pen;   /* pen */
  int   texts; /* table that has the lines */
  int   i;     /* line */
  int   track; /* track */

  if (group == MENU_MAIN || group == MENU_LEAGUE)
    start_league_page(state, &pen, screen);
  else
    start_page(&pen, screen);
  pen.colour = INK_LIGHT;
  put_text(&pen, SELECT);
  texts = TEXT_STRINGS;
  if (group == MENU_MODE || group == MENU_ADD || group == MENU_DIVISIONS)
    texts = MENU_TEXTS;
  for (i = 0; i < count; i++)
  {
    draw_item(&pen, i, i == selected ? BUTTON_SELECTED : BUTTON_PLAIN);
    put(&pen, '1' + i);
    put(&pen, '.');
    put(&pen, ' ');
    put_text(&pen, texts + game_data[MENU_STRINGS + group + i]);
    if (group == MENU_DIVISIONS)
      put(&pen, '1' + i);
    else if (group == MENU_TRACKS && i < count - 1)
    {
      track = game_data[TRACK_IDS + state->selected_division * 2 + i];
      put_text(&pen, THE);
      put_part(&pen, TRACK_NAMES + track * NAME_SIZE, 15);
    }
  }
}

/**
 * runPlayerNameEntry: Draw the page that asks for a player's name
 *
 * Shows what has been typed so far.
 *
 * \param[out] screen Screen to draw in.
 * \param[in]  name   What the player has typed so far.
 */
void draw_name_page(scrstate_t *state, u32 *screen, const char *name)
{
  pen_t pen; /* pen */

  (void)state;
  start_page(&pen, screen);
  put_text(&pen, NAME);
  draw_item(&pen, ITEM_MIDDLE, BUTTON_PLAIN);
  fill_box(screen, 0x6a, 0x85, 0x54, 1, 10);
  move_to(&pen, 0x0e, 0x10);
  put(&pen, '>');
  put_string(&pen, name);
}

/**
 * showLoadGameMenu: Draw the page that asks for the name of a saved game
 *
 * Conv: The original has a list of the 30 games on its own disc. Here the host
 *       has files, so this asks for a name.
 *
 * \param[out] screen    Screen to draw in.
 * \param[in]  is_saving Non-zero to save, zero to load.
 * \param[in]  name      What the player has typed so far.
 */
void draw_file_page(scrstate_t *state,
                    u32        *screen,
                    int         is_saving,
                    const char *name)
{
  pen_t pen; /* pen */

  (void)state;
  start_page(&pen, screen);
  pen.colour = INK_HEADER;
  put_text(&pen, is_saving ? SAVE_GAME : LOAD_GAME);
  draw_item(&pen, ITEM_MIDDLE, BUTTON_PLAIN);
  put_text(&pen, FILE_NAME + PLACE_BYTES);
  put_string(&pen, name);
}

/**
 * displayMessageWithColors: Draw the page that reports a failure
 *
 * The words are those that the original uses for its discs.
 *
 * \param[out] screen    Screen to draw in.
 * \param[in]  is_saving Non-zero if the game was to be saved.
 */
void draw_file_error(scrstate_t *state, u32 *screen, int is_saving)
{
  pen_t pen; /* pen */

  (void)state;
  start_page(&pen, screen);
  pen.colour = INK_HEADER;
  put_text(&pen, is_saving ? SAVE_GAME : LOAD_GAME);
  draw_item(&pen, ITEM_MIDDLE, BUTTON_PLAIN);
  put_text(&pen, is_saving ? DISC_ERROR : BAD_DATA);
}

/**
 * displaySinglePlayerResults: Draw the portraits of all the drivers
 *
 * They are in the order of the league.
 *
 * \param[out] screen Screen to draw in.
 */
void draw_drivers(const scrstate_t *state, u32 *screen)
{
  int i; /* place in the league */

  draw_image(screen, 0, 0, game_data + DRIVERS_IMAGE, GROUPS, PICTURE_HEIGHT);
  for (i = 0; i < DRIVERS; i++)
    draw_face(state, screen, state->league_standings[i], PLACE_DRIVERS + i, 0);
}

/**
 * displayRaceMatchupScreen: Choose the track for a race of the league
 *
 * There are two in each division, which take turns.
 */
static void choose_league_track(scrstate_t *state)
{
  choose_track(state,
               state->shown_division,
               (state->additional_player_count ? state->remaining_races ^ 1
                                               : state->current_race_number) &
                   1);
}

/**
 * displayRaceMatchupScreen: Draw the page before a race
 *
 * Shows both drivers, the track and its records.
 *
 * \param[out] screen Screen to draw in.
 */
void draw_matchup(scrstate_t *state, u32 *screen)
{
  pen_t pen; /* pen */

  start_league_page(state, &pen, screen);
  choose_league_track(state);
  put_progress(state, &pen, 0x0b);
  put_text(&pen, BIG_VERSUS);
  choose_drivers(state);
  draw_face(state, screen, state->player1_id, PLACE_MATCHUP, 0);
  draw_face(state, screen, state->player2_id, PLACE_MATCHUP + 1, 0);
  put_track(state, &pen, 0x14);
  fetch_records(state);
  put_records(state, &pen, ITEM_RECORDS, BUTTON_RECORDS);
}

/**
 * displayRaceMatchupScreen: Draw the page about new records
 *
 * Shows only the records that were broken.
 *
 * \param[out] screen Screen to draw in.
 */
void draw_new_records(scrstate_t *state, u32 *screen)
{
  pen_t pen; /* pen */

  start_league_page(state, &pen, screen);
  choose_league_track(state);
  put_track(state, &pen, 0x0b);
  pen.colour = INK_LIGHT;
  put_text(&pen, NEW_RECORD);
  if ((state->display_flags & 0xc0) == 0xc0)
    put_text(&pen, PLURAL);
  put_records(state, &pen, ITEM_NEW_RECORD, BUTTON_SELECTED);
}

/**
 * displayRaceMatchupScreenAlt: Draw the page that says who won the race
 *
 * Shows the winner and the driver of the fastest lap.
 *
 * \param[out] screen Screen to draw in.
 */
void draw_round_result(scrstate_t *state, u32 *screen)
{
  pen_t pen; /* pen */

  start_league_page(state, &pen, screen);
  choose_league_track(state);
  pen.drop = BUTTON_SHIFT;
  put_progress(state, &pen, 0x0a);
  choose_drivers(state);
  draw_item(&pen, ITEM_ROUND, BUTTON_PLAIN);
  put_name(state, &pen, state->player1_id);
  put_text(&pen, VERSUS);
  put_name(state, &pen, state->player2_id);
  pen.colour = INK_LIGHT;
  pen.drop   = 0;
  put_text(&pen, RESULT);
  pen.drop = BUTTON_SHIFT;
  put_text(&pen, WINNER);
  draw_face(state, screen, state->race_winner, PLACE_ROUND, 0);
  draw_face(state, screen, state->fastest_driver, PLACE_ROUND + 1, 0);
}

/**
 * displayLeagueStandingsTable: Draw the table of a single player's division
 *
 * Shows the three drivers in order.
 *
 * \param[out] screen Screen to draw in.
 */
void draw_division_table(scrstate_t *state, u32 *screen)
{
  static const u8  shifts[3] = {14, 9, 4};
  static const int texts[4]  = {RACED, WINS, LAPS_WON, POINTS};
  static const u8  rows[4]   = {0x13, 0x15, 0x16, 0x18};
  pen_t            pen;       /* pen */
  const int       *values[4]; /* numbers for the texts */
  int              first;     /* place of the leader */
  int              i;         /* place in the division */
  int              driver;    /* driver */
  int              j;         /* text */

  values[0] = state->races_driven;
  values[1] = state->race_wins;
  values[2] = state->fastest_laps;
  values[3] = state->ranking_scores;
  start_league_page(state, &pen, screen);
  pen.drop   = BUTTON_SHIFT;
  pen.indent = 4;
  put_text(&pen, PLACINGS);
  pen.indent = 0;
  division_places(state, state->shown_division, &first);
  for (i = 0; i < 3; i++)
  {
    driver = state->sorted_standings[first + i];
    draw_face(state, screen, driver, PLACE_TABLE + i, shifts[i]);
    for (j = 0; j < 4; j++)
    {
      move_to(&pen, 4 + i * 11, rows[j]);
      pen.drop   = j & 1 ? 0 : BUTTON_SHIFT;
      pen.colour = INK_HEADER;
      put_text(&pen, texts[j]);
      pen.colour = INK_LIGHT;
      put_number(&pen, values[j][driver]);
    }
  }
}

/**
 * renderStandingsEntry: Draw the lines of a table with several players
 *
 * Draws one line for each player, the leader first.
 *
 * \param[in]     state    Game state.
 * \param[in,out] pen      Pen.
 * \param[in]     row      Row of the first line.
 * \param[in]     is_times Non-zero to show times, zero to show points.
 */
static void put_players(const scrstate_t *state,
                        pen_t            *pen,
                        int               row,
                        int               is_times)
{
  int first;  /* place of the leader */
  int end;    /* place after the last */
  int i;      /* place */
  int driver; /* driver */

  end = division_places(state, state->shown_division, &first);
  draw_button(pen, row, BUTTON_PLAIN, state->additional_player_count + 1);
  for (i = first; i < end; i++)
  {
    driver = state->sorted_standings[i];
    move_to(pen, BUTTON_LEFT, row++);
    put_name(state, pen, driver);
    put(pen, ' ');
    if (is_times)
    {
      put_slot(state, pen, driver);
      pen->column += 2;
      put_slot(state, pen, TOTALS + driver);
      continue;
    }
    put_number(pen, state->races_driven[driver]);
    pen->column += 2;
    put_number(pen, state->race_wins[driver]);
    pen->column += 2;
    put_number(pen, state->fastest_laps[driver]);
    pen->column += 3;
    put_number(pen, state->ranking_scores[driver]);
  }
}

/**
 * displayLeagueRaceResults: Draw the table of several players
 *
 * Shows either their points or their best times.
 *
 * \param[out] screen   Screen to draw in.
 * \param[in]  is_times Non-zero to show the times of this series, zero to show
 *                      the points.
 */
void draw_players_table(scrstate_t *state, u32 *screen, int is_times)
{
  pen_t pen; /* pen */

  start_league_page(state, &pen, screen);
  sort_standings(state);
  if (is_times)
  {
    put_track(state, &pen, 0x0b);
    pen.colour = INK_LIGHT;
    put_text(&pen, TIMES_TITLE);
  }
  else
  {
    pen.colour = INK_LIGHT;
    put_text(&pen, RESULTS_TABLE);
    if (state->race_series_counter >= SEASON_SERIES - 1)
    {
      pen.colour = INK_HEADER;
      pen.drop   = BUTTON_SHIFT;
      put_text(&pen, FINAL_SEASON);
    }
  }
  put_players(state, &pen, TABLE_ROW, is_times);
}

/**
 * displayLeagueRaceResults: Draw the bonus points of a series
 *
 * Gives them too. The table of times is below them.
 *
 * \param[out] screen Screen to draw in.
 */
void draw_bonuses(scrstate_t *state, u32 *screen)
{
  pen_t pen;   /* pen */
  int   count; /* players after the first */
  int   row;   /* row of the track, then of the button, then of the table */

  count = state->additional_player_count;
  start_page(&pen, screen);
  state->shown_division = state->current_division;
  move_to(&pen, 0x0b, 9);
  put_text(&pen, BONUS_POINTS);
  if (count >= 5)
    pen.drop = BUTTON_SHIFT;
  row = game_data[BONUS_ROWS + count];
  put_track(state, &pen, row);
  row += 2;
  draw_button(&pen, row, BUTTON_CONFIRMED, 2);
  put_text(&pen, RACE_TIME);
  if (state->best_race_record_holder)
  {
    put_name(state, &pen, state->best_race_record_holder);
    put_text(&pen, TWO_POINTS);
  }
  move_to(&pen, BUTTON_LEFT, row + 1);
  put_text(&pen, BEST_LAP_TEXT);
  if (state->best_lap_record_holder)
  {
    put_name(state, &pen, state->best_lap_record_holder);
    put_text(&pen, ONE_POINT);
  }
  give_bonuses(state);

  row        = game_data[BONUS_TABLE_ROWS + count];
  pen.colour = INK_LIGHT;
  if (count != 5 && count != 6)
    pen.drop = 0;
  move_to(&pen, game_data[TIMES_TITLE + 1], row);
  put_text(&pen, TIMES_TITLE + PLACE_BYTES);
  put_players(state, &pen, row + (count == 7 ? 1 : 2), 1);
}

/**
 * displayPostRaceStandings: Draw the promotion and relegation of a season
 *
 * Includes the part of updateLeagueStandingsAfterRace that draws.
 *
 * \param[out] screen Screen to draw in.
 */
void draw_changes(scrstate_t *state, u32 *screen)
{
  pen_t pen;    /* pen */
  int   first;  /* place of the division's leader */
  int   end;    /* place after its last driver */
  int   winner; /* leader */
  int   item;   /* next button */

  start_league_page(state, &pen, screen);
  end    = division_places(state, state->shown_division, &first);
  winner = state->sorted_standings[first];
  move_to(&pen, 0x0f, 0x0c);
  put_text(&pen, CHANGES);
  item = ITEM_MIDDLE;

  if (first == 0 && winner == state->current_player_id &&
      state->current_player_context)
  {
    draw_item(&pen, item, BUTTON_PLAIN);
    put_text(&pen, EXCELLENT);
    return;
  }
  if (first != 0 || winner == state->current_player_id)
  {
    draw_item(&pen, item++, BUTTON_PLAIN);
    put_text(&pen, PROMOTION);
    put_name(state, &pen, winner);
    if (first == 0)
    {
      draw_item(&pen, item, BUTTON_PLAIN);
      put_text(&pen, TO_SUPER);
      return;
    }
  }
  if (end != DRIVERS)
  {
    draw_item(&pen, item, BUTTON_PLAIN);
    put_text(&pen, RELEGATION);
    put_name(state, &pen, state->sorted_standings[end - 1]);
  }
}

/**
 * displayTrackRecordsScreen: Draw the records of all the tracks
 *
 * Each league has its own.
 *
 * \param[out] screen Screen to draw in.
 */
void draw_records(const scrstate_t *state, u32 *screen)
{
  pen_t     pen;    /* pen */
  const u8 *record; /* record */
  int       track;  /* place of the track in the league */
  int       i;      /* 0 for the lap, 1 for the race */
  int       j;      /* character */

  unpack_image(game_data + RECORDS_IMAGE, screen);
  pen.screen = screen;
  pen.base   = 0;
  pen.drop   = 0;
  pen.indent = 2;
  if (state->current_player_context)
  {
    pen.colour = 7;
    put_text(&pen, SUPER_RECORDS);
  }
  pen.colour = 8;
  put_text(&pen, RECORDS_TITLE);
  for (track = SCR_TRACKS - 1; track >= 0; track--)
  {
    move_to(&pen, 0, (SCR_TRACKS - 1 - track) * 2 + 9);
    pen.indent = 1;
    pen.colour = INK_HEADER;
    put_part(&pen, TRACK_LETTERS + track * 2, 2);
    put(&pen, ' ');
    pen.indent = 4;
    for (i = 0; i < 2; i++)
    {
      record     = (i ? state->race_records : state->lap_records) +
                   (track + (state->current_player_context ? SCR_TRACKS : 0)) *
                       NAME_SIZE;
      pen.colour = 7;
      for (j = 0; j < SHOWN_NAME; j++)
        put(&pen, *record++);
      pen.colour = INK_HEADER;
      put(&pen, ' ');
      pen.indent--;
      put_time(&pen, record[0], record[1], record[2]);
      pen.column += 2;
      pen.indent  = 2;
    }
  }
}

/**
 * displayResultScreen: Draw a picture for the result of a race
 *
 * The picture fills the screen.
 *
 * \param[out] screen  Screen to draw in.
 * \param[in]  picture PICTURE_* picture.
 *
 * \return             Its palette, as an offset in the game data.
 */
int draw_result_picture(u32 *screen, int picture)
{
  static const int pictures[4] = {0x3607c, 0x3c83e, 0x2f0b6, 0x4274c};
  const u8        *data; /* picture */

  /* Bit 7 of the first word means that the image is packed. The palette
   * follows, then the image. */
  data = game_data + pictures[picture];
  if (NEGATIVE(data[0]))
    unpack_image(data + 0x22, screen);
  else
    draw_image(screen, 0, 0, data + 0x22, GROUPS, PICTURE_HEIGHT);
  return pictures[picture] + 2;
}
