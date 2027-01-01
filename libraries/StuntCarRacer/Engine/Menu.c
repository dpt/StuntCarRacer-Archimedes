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
 * The flow of the game between races: the menus, the season and the pages
 * before and after a race.
 *
 * The original calls each page in turn and waits for a key inside it. Here
 * the host owns the loop, so scr_menu() takes one event at a time and the page
 * tells it what the event means. A page is drawn in the screen that is not
 * shown, then the screens change places.
 *
 * Left out: the link to another computer, and the moment in which the original
 * shows the chosen line of a menu in another colour.
 */

#include "StuntCarRacer/StuntCarRacer.h"

#include "StuntCarRacer/Engine/League.h"
#include "StuntCarRacer/Engine/Maths.h"
#include "StuntCarRacer/Engine/Race.h"
#include "StuntCarRacer/Engine/Screens.h"
#include "StuntCarRacer/Engine/State.h"

/* ----------------------------------------------------------------------- */

#define PLAYER_NAMES 0x105ab /* playerNames */
#define YOU          11
#define MOST_PLAYERS 7    /* after the first */
#define RACE         0x80 /* selected_track_in_division, against an opponent */
#define FILE_NAME    8    /* characters */
#define CANCEL_TRACK 2    /* line of the menu of tracks */

/* Pages. Those before PAGE_NAME are menus. */
enum
{
  PAGE_MODE,
  PAGE_ADD,
  PAGE_MAIN,
  PAGE_LEAGUE,
  PAGE_DIVISION,
  PAGE_TRACK,
  PAGE_NAME,
  PAGE_FILE,
  PAGE_FILE_ERROR,
  PAGE_DRIVERS, /* portraits, or the table of several players */
  PAGE_RECORDS,
  PAGE_MATCHUP,
  PAGE_RACE, /* the host runs the race */
  PAGE_RESULT,
  PAGE_NEW_RECORDS,
  PAGE_ROUND,
  PAGE_TABLE,
  PAGE_TIMES,
  PAGE_BONUSES,
  PAGE_SERIES,
  PAGE_CHANGES,
  PAGE_PROMOTION
};

/* Menus, in the order of their pages */
static const struct
{
  int group; /* MENU_* */
  int count; /* lines */
} menus[PAGE_NAME] = {{MENU_MODE, 2},
                      {MENU_ADD, 2},
                      {MENU_MAIN, 4},
                      {MENU_LEAGUE, 4},
                      {MENU_DIVISIONS, DIVISIONS},
                      {MENU_TRACKS, 3}};

/* ----------------------------------------------------------------------- */

/**
 * displayRaceEndScreen: Choose the picture for the result of a race
 *
 * A car that lost may also be a wreck.
 *
 * \return PICTURE_* picture.
 */
static int result_picture(const scrstate_t *state)
{
  if (!NEGATIVE(state->race_outcome_flags))
    return PICTURE_WON;
  return HIGH(state->track_offset_adjustment) ? PICTURE_WRECKED : PICTURE_LOST;
}

/**
 * Draw the current page
 *
 * Draws in the hidden screen, then shows it.
 *
 * \return SCR_MENU_FADE if it has another palette, or SCR_MENU_SHOW.
 */
static int draw_page(scrstate_t *state)
{
  menu_t *menu;    /* where the player is */
  u32    *screen;  /* hidden screen */
  int     palette; /* palette of the page */
  int     answer;  /* what the host must do */

  menu    = &state->menu;
  screen  = state->screen[!state->frame_buffer_toggle];
  palette = MENU_PALETTE;
  switch (menu->page)
  {
  case PAGE_NAME:
    draw_name_page(state, screen, menu->name);
    break;
  case PAGE_FILE:
    draw_file_page(state, screen, menu->is_saving, menu->name);
    break;
  case PAGE_FILE_ERROR:
    draw_file_error(state, screen, menu->is_saving);
    break;
  case PAGE_DRIVERS:
    if (state->additional_player_count)
    {
      draw_players_table(state, screen, 0);
      break;
    }
    draw_drivers(state, screen);
    palette = DRIVERS_PALETTE;
    break;
  case PAGE_RECORDS:
    draw_records(state, screen);
    palette = RECORDS_PALETTE;
    break;
  case PAGE_MATCHUP:
    draw_matchup(state, screen);
    break;
  case PAGE_RESULT:
    palette = draw_result_picture(screen, result_picture(state));
    break;
  case PAGE_NEW_RECORDS:
    draw_new_records(state, screen);
    break;
  case PAGE_ROUND:
    draw_round_result(state, screen);
    break;
  case PAGE_TABLE:
    if (state->additional_player_count)
      draw_players_table(state, screen, 0);
    else
      draw_division_table(state, screen);
    break;
  case PAGE_TIMES:
    draw_players_table(state, screen, 1);
    break;
  case PAGE_BONUSES:
    draw_bonuses(state, screen);
    break;
  case PAGE_SERIES:
    draw_players_table(state, screen, 0);
    break;
  case PAGE_CHANGES:
    draw_changes(state, screen);
    break;
  case PAGE_PROMOTION:
    palette = draw_result_picture(screen, PICTURE_PROMOTED);
    break;
  default:
    draw_menu(state,
              screen,
              menus[menu->page].group,
              menus[menu->page].count,
              menu->selected);
    break;
  }
  state->frame_buffer_toggle ^= 0x80;
  answer        = palette == menu->palette ? SCR_MENU_SHOW : SCR_MENU_FADE;
  menu->palette = palette;
  return answer;
}

/**
 * Go to a page
 *
 * Selects the line of a menu that the player most likely wants.
 *
 * \param[in] page PAGE_* page.
 *
 * \return         What the host must do.
 */
static int open_page(scrstate_t *state, int page)
{
  menu_t *menu; /* where the player is */

  menu           = &state->menu;
  menu->page     = page;
  menu->selected = 0;
  menu->typed    = 0;
  menu->name[0]  = '\0';
  switch (page)
  {
  case PAGE_MAIN:
    menu->selected = NEGATIVE(state->selected_track_in_division) ? 2 : 1;
    break;
  case PAGE_LEAGUE:
    menu->selected = 3;
    break;
  case PAGE_DIVISION:
    menu->selected = DIVISIONS - 1 - state->current_division;
    break;
  case PAGE_TRACK:
    menu->selected = state->selected_track_in_division & 1;
    break;
  }
  return draw_page(state);
}

/* ----------------------------------------------------------------------- */

/**
 * gameStateTransition: Go to the next race of the series
 *
 * Counts the races that the player does not drive in. After the last race it
 * goes to the pages for the end of the series.
 *
 * \return What the host must do.
 */
static int next_race(scrstate_t *state)
{
  while (state->current_race_number < state->race_count)
  {
    state->shown_division = state->current_division;
    choose_drivers(state);
    if (state->player1_id == state->current_player_id ||
        state->player2_id == state->current_player_id)
    {
      state->opponent_id   = state->player1_id == state->current_player_id
                                 ? state->player2_id
                                 : state->player1_id;
      state->display_flags = 0xc0;
      return open_page(state, PAGE_MATCHUP);
    }
    count_race(state);
    state->race_series_progress++;
    state->current_race_number++;
  }
  state->current_race_number = 0;
  return open_page(
      state, state->additional_player_count ? PAGE_BONUSES : PAGE_CHANGES);
}

/**
 * gameStateTransition: Finish a race and go to the next one
 *
 * This is after the pages about the race.
 *
 * \return What the host must do.
 */
static int finish_race(scrstate_t *state)
{
  state->race_series_progress++;
  state->current_race_number++;
  return next_race(state);
}

/**
 * gameStateTransition: End a series of several players
 *
 * There are two, one on each track of the division, and four times two make a
 * season.
 *
 * \return What the host must do.
 */
static int finish_series(scrstate_t *state)
{
  if (state->remaining_races > 0)
  {
    state->remaining_races--;
    clear_times(state);
    return next_race(state);
  }
  state->race_series_counter++;
  if (state->race_series_counter >= SEASON_SERIES)
    clear_results(state);
  return open_page(state, PAGE_MAIN);
}

/**
 * displayPostRaceStandings: End the season of a single player
 *
 * Drivers change divisions here, after the page that tells of it.
 *
 * \return What the host must do.
 */
static int finish_season(scrstate_t *state)
{
  int first; /* place of the division's leader */

  division_places(state, state->current_division, &first);
  state->menu.is_promoted =
      state->sorted_standings[first] == state->current_player_id &&
      !(first == 0 && state->current_player_context);
  end_season(state);
  clear_results(state);
  return open_page(state,
                   state->menu.is_promoted ? PAGE_PROMOTION : PAGE_DRIVERS);
}

/**
 * Count the race that the host has run
 *
 * Practice does not count.
 *
 * \return What the host must do.
 */
static int after_race(scrstate_t *state)
{
  state->menu.palette = 0;
  if (!NEGATIVE(state->selected_track_in_division))
    return open_page(state, PAGE_TRACK);
  keep_records(state);
  count_race(state);
  return open_page(state, PAGE_RESULT);
}

/* ----------------------------------------------------------------------- */

/**
 * handleMainMenu: Do what the player chose in a menu
 *
 * Serves all of the menus.
 *
 * \return What the host must do.
 */
static int choose_line(scrstate_t *state)
{
  menu_t *menu; /* where the player is */
  int     line; /* chosen line */

  menu = &state->menu;
  line = menu->selected;
  switch (menu->page)
  {
  case PAGE_MODE:
    state->additional_player_count = 0;
    menu->is_several               = line;
    return open_page(state, PAGE_NAME);

  case PAGE_ADD:
    if (line == 0)
    {
      state->additional_player_count++;
      return open_page(state, PAGE_NAME);
    }
    /* One player is not enough. */
    return open_page(state,
                     state->additional_player_count ? PAGE_DRIVERS : PAGE_ADD);

  case PAGE_MAIN:
    if (line == 0)
      return open_page(state, PAGE_RECORDS);
    if (line == 1)
      return open_page(state, PAGE_DIVISION);
    if (line == 3)
      return open_page(state, PAGE_LEAGUE);
    keep_season(state);
    state->selected_track_in_division = RACE;
    start_series(state);
    clear_times(state);
    return next_race(state);

  case PAGE_LEAGUE:
    if (line == 3)
      return open_page(state, PAGE_MAIN);
    if (line == 2)
    {
      clear_results(state);
      if (state->additional_player_count || !replay_season(state))
        start_career(state);
      return open_page(state, PAGE_DRIVERS);
    }
    menu->is_saving = line;
    return open_page(state, PAGE_FILE);

  case PAGE_DIVISION:
    state->selected_division = DIVISIONS - 1 - line;
    return open_page(state, PAGE_TRACK);

  default: /* PAGE_TRACK */
    if (line == CANCEL_TRACK)
      return open_page(state, PAGE_MAIN);
    state->selected_track_in_division = line;
    choose_track(state, state->selected_division, line);
    menu->page = PAGE_RACE;
    return SCR_MENU_RACE;
  }
}

/**
 * displayMenu: Take an event in a menu
 *
 * The digits select lines too.
 *
 * \param[in] event Event.
 *
 * \return          What the host must do.
 */
static int menu_event(scrstate_t *state, int event)
{
  menu_t *menu; /* where the player is */
  int     line; /* line to select */

  menu = &state->menu;
  line = menu->selected;
  if (event == SCR_MENU_FIRE)
    return choose_line(state);
  if (event == SCR_MENU_UP)
    line--;
  else if (event == SCR_MENU_DOWN)
    line++;
  else
    line = event - '1';
  if (line < 0 || line >= menus[menu->page].count || line == menu->selected)
    return SCR_MENU_WAIT;
  menu->selected = line;
  return draw_page(state);
}

/**
 * inputTextString: Type a character
 *
 * Also deletes the last one.
 *
 * \param[in] c    Character.
 * \param[in] most Most characters in the text.
 *
 * \return         What the host must do.
 */
static int type(scrstate_t *state, int c, int most)
{
  menu_t *menu; /* where the player is */

  menu = &state->menu;
  if (c == SCR_MENU_DELETE)
  {
    if (menu->typed == 0)
      return SCR_MENU_WAIT;
    menu->name[--menu->typed] = '\0';
    return draw_page(state);
  }
  if (menu->typed >= most)
    return SCR_MENU_WAIT;
  menu->name[menu->typed++] = c;
  menu->name[menu->typed]   = '\0';
  return draw_page(state);
}

/**
 * runPlayerNameEntry: Take an event while the player types a name
 *
 * A player who types nothing is called Player.
 *
 * \param[in] event Event.
 *
 * \return          What the host must do.
 */
static int name_event(scrstate_t *state, int event)
{
  const char *name;      /* name to keep */
  int        *to;        /* where to keep it */
  int         i;         /* character */
  int         is_ending; /* past the end of the name */

  if (event == SCR_MENU_RETURN)
  {
    name      = state->menu.typed ? state->menu.name : "Player";
    to        = state->player_names +
                (YOU - state->additional_player_count) * NAME_SIZE;
    is_ending = 0;
    for (i = 0; i < TYPED_SIZE; i++)
    {
      is_ending = is_ending || name[i] == '\0';
      to[i]     = is_ending ? ' ' : name[i];
    }
    return open_page(state,
                     state->menu.is_several &&
                             state->additional_player_count < MOST_PLAYERS
                         ? PAGE_ADD
                         : PAGE_DRIVERS);
  }
  if ((event == ' ' && state->menu.typed) || event == SCR_MENU_DELETE ||
      (event >= '.' && event <= ':') || (event >= 'A' && event <= 'Z') ||
      (event >= 'a' && event <= 'z'))
    return type(state, event, TYPED_SIZE);
  return SCR_MENU_WAIT;
}

/**
 * Take an event while the player chooses a file
 *
 * Typing nothing goes back to the main menu.
 *
 * \param[in] event Event.
 *
 * \return          What the host must do.
 */
static int file_event(scrstate_t *state, int event)
{
  switch (event)
  {
  case SCR_MENU_RETURN:
    if (state->menu.typed == 0)
      return open_page(state, PAGE_MAIN);
    return state->menu.is_saving ? SCR_MENU_SAVE : SCR_MENU_LOAD;
  case SCR_MENU_DONE:
    return open_page(state, state->menu.is_saving ? PAGE_MAIN : PAGE_DRIVERS);
  case SCR_MENU_FAILED:
    return open_page(state, PAGE_FILE_ERROR);
  }
  if (event >= 'a' && event <= 'z')
    event += 'A' - 'a';
  if (event == SCR_MENU_DELETE || (event >= '0' && event <= '9') ||
      (event >= 'A' && event <= 'Z'))
    return type(state, event, FILE_NAME);
  return SCR_MENU_WAIT;
}

/**
 * Leave a page that only waits for the player
 *
 * The order of the pages is here.
 *
 * \return What the host must do.
 */
static int leave_page(scrstate_t *state)
{
  switch (state->menu.page)
  {
  case PAGE_MATCHUP:
    state->menu.page = PAGE_RACE;
    return SCR_MENU_RACE;
  case PAGE_RESULT:
    return open_page(state,
                     state->display_flags ? PAGE_NEW_RECORDS : PAGE_ROUND);
  case PAGE_NEW_RECORDS:
    state->display_flags = 0;
    return open_page(state, PAGE_ROUND);
  case PAGE_ROUND:
    return open_page(state, PAGE_TABLE);
  case PAGE_TABLE:
    if (state->additional_player_count)
      return open_page(state, PAGE_TIMES);
    return finish_race(state);
  case PAGE_TIMES:
    return finish_race(state);
  case PAGE_BONUSES:
    return open_page(state, PAGE_SERIES);
  case PAGE_SERIES:
    return finish_series(state);
  case PAGE_CHANGES:
    return finish_season(state);
  case PAGE_PROMOTION:
    return open_page(state, PAGE_DRIVERS);
  default:
    return open_page(state, PAGE_MAIN);
  }
}

/* ----------------------------------------------------------------------- */

/**
 * startGame: Start the front end
 *
 * Starts a new career, for which it asks who plays. The records stay.
 *
 * \return What the host must do, SCR_MENU_*.
 */
int scr_menu_start(scrstate_t *state)
{
  int i; /* character */

  state->random.high = state->saved_random_seed1;
  state->random.low  = state->saved_random_seed3;
  for (i = 0; i < (int)NELEMS(state->player_names); i++)
    state->player_names[i] = game_data[PLAYER_NAMES + i];
  state->additional_player_count    = 0;
  state->selected_track_in_division = 0;
  state->current_player_id          = YOU;
  state->season.is_kept             = 0;
  state->menu.palette               = 0;
  start_career(state);
  return open_page(state, PAGE_MODE);
}

/**
 * Tell the front end what happened
 *
 * Does what the event means on the current page.
 *
 * \param[in] event Character or SCR_MENU_* event.
 *
 * \return          What the host must do, SCR_MENU_*.
 */
int scr_menu(scrstate_t *state, int event)
{
  int page; /* current page */

  page = state->menu.page;
  if (page == PAGE_RACE)
    return event == SCR_MENU_RACED ? after_race(state) : SCR_MENU_WAIT;
  if (page == PAGE_NAME)
    return name_event(state, event);
  if (page == PAGE_FILE)
    return file_event(state, event);
  if (event == ' ' || event == SCR_MENU_RETURN)
    event = SCR_MENU_FIRE;
  if (page < PAGE_NAME)
    return menu_event(state, event);
  return event == SCR_MENU_FIRE ? leave_page(state) : SCR_MENU_WAIT;
}

/**
 * Find the palette of the front end's last picture
 *
 * The host shows the picture with it.
 *
 * \return Offset in the data.
 */
int scr_menu_palette(const scrstate_t *state)
{
  return state->menu.palette;
}

/**
 * Get the name of the file to load or save
 *
 * The name is what the player typed.
 *
 * \return Name of 1 to 8 capital letters and digits.
 */
const char *scr_menu_file_name(const scrstate_t *state)
{
  return state->menu.name;
}

/**
 * animatePaletteToTarget: Move a palette one step towards another
 *
 * Includes fadeToColor, which gives all colours the same target.
 *
 * \param[in,out] palette Sixteen colours, $0RGB with three bits for each gun.
 * \param[in]     target  Offset of the new palette in the data.
 * \param[in]     is_out  Non-zero to fade all colours to the new first one.
 *
 * \return                Non-zero if the palette changed.
 */
int scr_fade(u16 *palette, int target, int is_out)
{
  int       is_changed; /* a colour moved */
  int       i;          /* colour */
  const u8 *p;          /* its target */
  int       want;       /* value of the target */
  int       gun;        /* lowest bit of the gun */
  int       difference; /* between the two values of the gun */

  is_changed = 0;
  for (i = 0; i < 16; i++)
  {
    p    = game_data + target + (is_out ? 0 : i * 2);
    want = p[0] << 8 | p[1];
    for (gun = 0x001; gun <= 0x100; gun <<= 4)
    {
      difference = (want & gun * 15) - (palette[i] & gun * 15);
      if (difference == 0)
        continue;
      palette[i] += difference > 0 ? gun : -gun;
      is_changed  = 1;
    }
  }
  return is_changed;
}
