/**
 * StuntCarRacer.h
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

#ifndef STUNTCARRACER_H
#define STUNTCARRACER_H

#include "C99/Types.h"

/* ----------------------------------------------------------------------- */

#define SCR_API

/* ----------------------------------------------------------------------- */

/* The original program's data, which the host loads. */
#define SCR_DATA_SIZE 408540

/* A picture has 40 words a row, each of eight 4-bit pixels, the leftmost in
 * the lowest bits. */
#define SCR_WIDTH     320
#define SCR_HEIGHT    200
#define SCR_ROW_WORDS (SCR_WIDTH / 8)

/* Palettes, as offsets in the data: 16 big-endian words of $0RGB, with three
 * bits for each gun. */
#define SCR_RACE_PALETTE    0x11a84
#define SCR_PREVIEW_PALETTE 0x1d274

#define SCR_TRACKS    8
#define SCR_OPPONENTS 11
#define SCR_PRACTICE  (-1) /* in place of an opponent */

/* The player's controls */
#define SCR_INPUT_ACCELERATE 0x01
#define SCR_INPUT_BRAKE      0x02
#define SCR_INPUT_LEFT       0x04
#define SCR_INPUT_RIGHT      0x08
#define SCR_INPUT_BOOST      0x10

/* Sounds */
#define SCR_SAMPLE_EDGE      1 /* scraping the edge of the road */
#define SCR_SAMPLE_COLLISION 2 /* the cars touch */
#define SCR_SAMPLE_IMPACT    3
#define SCR_SAMPLE_CREAK     4
#define SCR_SAMPLE_HOLE      5
#define SCR_SAMPLE_GROUND    6 /* scraping the ground */
#define SCR_SAMPLE_ENGINE    7 /* repeats until the host stops it */

/* ----------------------------------------------------------------------- */

/**
 * Holds the current state of the game.
 */
typedef struct scrstate scrstate_t;

/**
 * Create a game instance.
 *
 * Several can exist at once, but all must use the same data. The data and the
 * pictures belong to the caller and must outlive the instance. The two
 * pictures may be the same one.
 *
 * \param[in] data    The original program's data, of SCR_DATA_SIZE bytes.
 * \param[in] seed    Start of the random numbers.
 * \param[in] screen0 First picture to draw in.
 * \param[in] screen1 Second picture to draw in.
 *
 * \return            New instance, or NULL if there is no memory for it.
 */
SCR_API scrstate_t *scr_create(const u8 *data,
                               u32       seed,
                               u32      *screen0,
                               u32      *screen1);

/**
 * Destroy a game instance.
 */
SCR_API void scr_destroy(scrstate_t *state);

/* ----------------------------------------------------------------------- */

/* A host runs a race like this:
 *
 *   scr_set_race(state, track, opponent, is_super_league);
 *   scr_prepare_track(state);
 *   scr_draw_preview(), if wanted
 *   scr_start_race(state);
 *   show the picture scr_shown_screen(state)
 *   do
 *   {
 *     scr_race_tick(state) for each 50th of a second that has passed
 *     scr_set_controls(state, controls);
 *     is_over = scr_race_picture(state, how many 50ths passed);
 *     show the picture scr_shown_screen(state)
 *   }
 *   while (!is_over);
 *   wait for the player to press fire
 *   scr_end_race(state);
 */

/**
 * Choose the next race.
 *
 * \param[in] track           Track number, less than SCR_TRACKS.
 * \param[in] opponent        Opponent, less than SCR_OPPONENTS, or
 *                            SCR_PRACTICE.
 * \param[in] is_super_league Non-zero for the super league's faster cars.
 */
SCR_API void scr_set_race(scrstate_t *state,
                          int         track,
                          int         opponent,
                          int         is_super_league);

/**
 * Load the chosen track.
 */
SCR_API void scr_prepare_track(scrstate_t *state);

/**
 * Draw the whole track. Call this only between scr_prepare_track() and
 * scr_start_race().
 *
 * \param[out] screen Picture to draw in.
 * \param[in]  side   Side to see it from, 0 to 3.
 */
SCR_API void scr_draw_preview(scrstate_t *state, u32 *screen, int side);

/**
 * Put the cars on the track and draw the first picture.
 */
SCR_API void scr_start_race(scrstate_t *state);

/**
 * Do what the original does in each 50th of a second. Do not call this while
 * the race is paused.
 */
SCR_API void scr_race_tick(scrstate_t *state);

/**
 * Set the player's controls.
 *
 * \param[in] controls SCR_INPUT_* flags.
 */
SCR_API void scr_set_controls(scrstate_t *state, int controls);

/**
 * Move the race on and draw the next picture.
 *
 * \param[in] time The 50ths of a second since the last picture, at least 1.
 *
 * \return         1 at the end of the race, or 0.
 */
SCR_API int scr_race_picture(scrstate_t *state, int time);

/**
 * Write "PAUSED" on the picture that is shown now.
 */
SCR_API void scr_show_pause(scrstate_t *state);

/**
 * Tidy up after a race.
 */
SCR_API void scr_end_race(scrstate_t *state);

/**
 * Find which picture to show.
 *
 * \return 0 or 1, for the pictures given to scr_create().
 */
SCR_API int scr_shown_screen(const scrstate_t *state);

/* ----------------------------------------------------------------------- */

/**
 * Play a sound. The host supplies this.
 *
 * \param[in] number SCR_SAMPLE_* sound.
 */
void scr_play_sample(scrstate_t *state, int number);

/* ----------------------------------------------------------------------- */

#endif /* STUNTCARRACER_H */
