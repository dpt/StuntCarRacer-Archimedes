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

/* The title can follow it: a palette, then a picture. */
#define SCR_TITLE_SIZE (32 + SCR_WIDTH * SCR_HEIGHT / 2)
#define SCR_FULL_SIZE  (SCR_DATA_SIZE + SCR_TITLE_SIZE)

/* A picture has 40 words a row, each of eight 4-bit pixels, the leftmost in
 * the lowest bits. */
#define SCR_WIDTH     320
#define SCR_HEIGHT    200
#define SCR_ROW_WORDS (SCR_WIDTH / 8)

/* Palettes, as offsets in the data: 16 big-endian words of $0RGB, with three
 * bits for each gun. */
#define SCR_RACE_PALETTE    0x11a84
#define SCR_PREVIEW_PALETTE 0x1d274
#define SCR_TITLE_PALETTE   SCR_DATA_SIZE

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
#define SCR_SAMPLES          8

/* The Amiga's sound clock, in Hz, and the faster one for the engine */
#define SCR_SOUND_CLOCK  3546895
#define SCR_ENGINE_CLOCK (SCR_SOUND_CLOCK * 64)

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

/**
 * Draw the title. Call this only if it is there, after scr_create().
 *
 * \param[out] screen Picture to draw in.
 */
SCR_API void scr_draw_title(u32 *screen);

/* A host runs the whole game like this:
 *
 *   answer = scr_menu_start(state);
 *   forever
 *     SCR_MENU_SHOW: show the picture scr_shown_screen(state)
 *     SCR_MENU_FADE: the same, but fade from the old palette to the new one,
 *                    which is scr_menu_palette(state)
 *     SCR_MENU_RACE: run a race as below, without scr_set_race(), then
 *                    answer = scr_menu(state, SCR_MENU_RACED)
 *     SCR_MENU_SAVE: scr_save() and write the file scr_menu_file_name(state),
 *                    then answer = scr_menu(state, SCR_MENU_DONE) or
 *                    SCR_MENU_FAILED
 *     SCR_MENU_LOAD: the same with reading the file and scr_load()
 *     otherwise:     wait for a key, then answer = scr_menu(state, key)
 *
 * After each race of the league it may save the records too. */

/* What the player does. Other values are the codes of characters. */
#define SCR_MENU_DELETE 0x08
#define SCR_MENU_RETURN 0x0d
#define SCR_MENU_UP     0x100
#define SCR_MENU_DOWN   0x101
#define SCR_MENU_FIRE   0x102

/* What the host has done */
#define SCR_MENU_RACED  0x103
#define SCR_MENU_DONE   0x104
#define SCR_MENU_FAILED 0x105

/* What the host must do */
#define SCR_MENU_WAIT 0
#define SCR_MENU_SHOW 1
#define SCR_MENU_FADE 2
#define SCR_MENU_RACE 3
#define SCR_MENU_LOAD 4
#define SCR_MENU_SAVE 5

/* Sizes of files */
#define SCR_SAVE_SIZE    512
#define SCR_RECORDS_SIZE 518

/**
 * Start the front end, with a new career.
 *
 * \return What the host must do, SCR_MENU_*.
 */
SCR_API int scr_menu_start(scrstate_t *state);

/**
 * Tell the front end what happened.
 *
 * \param[in] event Character or SCR_MENU_* event.
 *
 * \return          What the host must do, SCR_MENU_*.
 */
SCR_API int scr_menu(scrstate_t *state, int event);

/**
 * Find the palette of the picture that the front end drew last.
 *
 * \return Offset in the data.
 */
SCR_API int scr_menu_palette(const scrstate_t *state);

/**
 * Get the name of the file to load or save.
 *
 * \return Name of 1 to 8 capital letters and digits.
 */
SCR_API const char *scr_menu_file_name(const scrstate_t *state);

/**
 * Move a palette one step towards another.
 *
 * To fade, call this each two 50ths of a second: first with is_out non-zero
 * and the old picture shown, then with is_out zero and the new one.
 *
 * \param[in,out] palette Sixteen colours, $0RGB with three bits for each gun.
 * \param[in]     target  Offset of the new palette in the data.
 * \param[in]     is_out  Non-zero to fade all colours to the new first one.
 *
 * \return                Non-zero if the palette changed.
 */
SCR_API int scr_fade(u16 *palette, int target, int is_out);

/**
 * Save the league.
 *
 * \param[out] block SCR_SAVE_SIZE bytes for the file.
 */
SCR_API void scr_save(const scrstate_t *state, u8 *block);

/**
 * Load a league. Changes nothing if it is not good.
 *
 * \param[in] block SCR_SAVE_SIZE bytes from a file.
 *
 * \return          Non-zero if it was loaded.
 */
SCR_API int scr_load(scrstate_t *state, const u8 *block);

/**
 * Save the track records.
 *
 * \param[out] block SCR_RECORDS_SIZE bytes for the file.
 */
SCR_API void scr_save_records(const scrstate_t *state, u8 *block);

/**
 * Load the track records. Changes nothing if they are not good.
 *
 * \param[in] block SCR_RECORDS_SIZE bytes from a file.
 *
 * \return          Non-zero if they were loaded.
 */
SCR_API int scr_load_records(scrstate_t *state, const u8 *block);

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
 * Describes a sample.
 */
typedef struct scr_sample
{
  int start;   /* offset in the data of its first byte, which is unsigned */
  int length;  /* bytes */
  int period;  /* ticks of SCR_SOUND_CLOCK for each byte */
  int volume;  /* 0 to 64 */
  int channel; /* 0 to 3. Each plays one sample at a time. */
} scr_sample_t;

/**
 * Describe a sample.
 *
 * \param[in]  data   The original program's data.
 * \param[in]  number SCR_SAMPLE_* sound.
 * \param[out] sample What the host needs to play it.
 */
SCR_API void scr_get_sample(const u8 *data, int number, scr_sample_t *sample);

/**
 * Get the period of the engine's sound, which changes after each
 * scr_race_tick(). Use it each time the sample repeats, in place of the one in
 * scr_sample_t.
 *
 * \return Ticks of SCR_ENGINE_CLOCK for each byte of the sample.
 */
SCR_API int scr_engine_period(const scrstate_t *state);

/**
 * Play a sound. The host supplies this. It must stop all sounds itself when a
 * race is paused or over, and start the engine again after a pause.
 *
 * \param[in] number SCR_SAMPLE_* sound.
 */
void scr_play_sample(scrstate_t *state, int number);

/* ----------------------------------------------------------------------- */

#endif /* STUNTCARRACER_H */
