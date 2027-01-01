/**
 * Screens.h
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

#ifndef STUNTCARRACER_SCREENS_H
#define STUNTCARRACER_SCREENS_H

#include "StuntCarRacer/Engine/State.h"

/* ----------------------------------------------------------------------- */

/* Palettes, as offsets in the game data. */
#define MENU_PALETTE    0x15532
#define DRIVERS_PALETTE 0x27376
#define RECORDS_PALETTE 0x224d0

/* Groups of menu lines. Each is an offset in menuStringOffsetTable. */
#define MENU_MAIN      0x00
#define MENU_LEAGUE    0x04
#define MENU_MODE      0x10
#define MENU_ADD       0x14
#define MENU_DIVISIONS 0x18
#define MENU_TRACKS    0x1c

/* Pictures for the result of a race */
enum
{
  PICTURE_WON,
  PICTURE_LOST,
  PICTURE_WRECKED,
  PICTURE_PROMOTED
};

/* ----------------------------------------------------------------------- */

/* Each of these draws a whole page. */

/**
 * Draw a menu.
 *
 * \param[in,out] state    Game state.
 * \param[out]    screen   Screen to draw in.
 * \param[in]     group    MENU_* group of lines.
 * \param[in]     count    Number of lines.
 * \param[in]     selected Selected line.
 */
void draw_menu(
    scrstate_t *state, u32 *screen, int group, int count, int selected);

/**
 * Draw the page that asks for a player's name.
 *
 * \param[in,out] state  Game state.
 * \param[out]    screen Screen to draw in.
 * \param[in]     name   What the player has typed so far.
 */
void draw_name_page(scrstate_t *state, u32 *screen, const char *name);

/**
 * Draw the page that asks for the name of a saved game.
 *
 * \param[in,out] state     Game state.
 * \param[out]    screen    Screen to draw in.
 * \param[in]     is_saving Non-zero to save, zero to load.
 * \param[in]     name      What the player has typed so far.
 */
void draw_file_page(scrstate_t *state,
                    u32        *screen,
                    int         is_saving,
                    const char *name);

/**
 * Draw the page that says that a game was not saved or loaded.
 *
 * \param[in,out] state     Game state.
 * \param[out]    screen    Screen to draw in.
 * \param[in]     is_saving Non-zero if the game was to be saved.
 */
void draw_file_error(scrstate_t *state, u32 *screen, int is_saving);

/**
 * Draw the portraits of all the drivers.
 *
 * \param[in]  state  Game state.
 * \param[out] screen Screen to draw in.
 */
void draw_drivers(const scrstate_t *state, u32 *screen);

/**
 * Draw the page before a race.
 *
 * Chooses the drivers and the track, and fetches the track's records.
 *
 * \param[in,out] state  Game state.
 * \param[out]    screen Screen to draw in.
 */
void draw_matchup(scrstate_t *state, u32 *screen);

/**
 * Draw the page about new records.
 *
 * \param[in,out] state  Game state.
 * \param[out]    screen Screen to draw in.
 */
void draw_new_records(scrstate_t *state, u32 *screen);

/**
 * Draw the page that says who won the race.
 *
 * \param[in,out] state  Game state.
 * \param[out]    screen Screen to draw in.
 */
void draw_round_result(scrstate_t *state, u32 *screen);

/**
 * Draw the table of a single player's division.
 *
 * \param[in,out] state  Game state.
 * \param[out]    screen Screen to draw in.
 */
void draw_division_table(scrstate_t *state, u32 *screen);

/**
 * Draw the table of several players.
 *
 * \param[in,out] state    Game state.
 * \param[out]    screen   Screen to draw in.
 * \param[in]     is_times Non-zero to show the times of this series, zero to
 *                         show the points.
 */
void draw_players_table(scrstate_t *state, u32 *screen, int is_times);

/**
 * Draw the bonus points at the end of a series with several players.
 *
 * Gives them too.
 *
 * \param[in,out] state  Game state.
 * \param[out]    screen Screen to draw in.
 */
void draw_bonuses(scrstate_t *state, u32 *screen);

/**
 * Draw the promotion and relegation at the end of a season.
 *
 * Call this before end_season().
 *
 * \param[in,out] state  Game state.
 * \param[out]    screen Screen to draw in.
 */
void draw_changes(scrstate_t *state, u32 *screen);

/**
 * Draw the records of all the tracks.
 *
 * \param[in]  state  Game state.
 * \param[out] screen Screen to draw in.
 */
void draw_records(const scrstate_t *state, u32 *screen);

/**
 * Draw a picture for the result of a race.
 *
 * \param[out] screen  Screen to draw in.
 * \param[in]  picture PICTURE_* picture.
 *
 * \return             Its palette, as an offset in the game data.
 */
int draw_result_picture(u32 *screen, int picture);

#endif /* STUNTCARRACER_SCREENS_H */
