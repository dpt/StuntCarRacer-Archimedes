/**
 * Main.c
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
 * A small host for the Mac: play a race without the menus, in silence.
 *
 * Usage: StuntCarRacer [practice] [super]
 *
 * It reads data/game.decrypted. Before a race, up and down choose the track,
 * left and right turn it and space starts. In a race the arrow keys drive,
 * space is boost and P pauses. Escape goes back.
 *
 * ponytail: no menus or sound yet; they come with plan steps 6 and 7.
 */

#include <stdlib.h>
#include <SDL3/SDL.h>

#include "StuntCarRacer/StuntCarRacer.h"

/* ----------------------------------------------------------------------- */

#define DATA_FILE "data/game.decrypted"
#define TICK      20 /* milliseconds */
#define SCALE     3

/* Most ticks in one picture. If slower than this, the race slows too. */
#define MOST_TICKS 12

/* Height of 200 lines on a PAL television, in pixels as wide as they are
 * high. */
#define HEIGHT 213

static u8           *data;
static u32           pictures[2][SCR_HEIGHT * SCR_ROW_WORDS];
static SDL_Renderer *renderer;
static SDL_Texture  *texture;

/**
 * Play a sample
 *
 * ponytail: silent until there is a mixer.
 *
 * \param[in] number Sample.
 */
void scr_play_sample(scrstate_t *state, int number)
{
  (void)state;
  (void)number;
}

/**
 * Show an error and leave
 *
 * Does not return.
 *
 * \param[in] what What went wrong.
 */
static void fail(const char *what)
{
  SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Stunt Car Racer", what, NULL);
  SDL_Log("%s: %s", what, SDL_GetError());
  SDL_Quit();
  exit(1);
}

/**
 * Find the next key pressed
 *
 * Leaves the program if the window is closed.
 *
 * \return Scancode of the key, or 0 if there is none.
 */
static int key_pressed(void)
{
  SDL_Event event; /* next event */

  while (SDL_PollEvent(&event))
  {
    if (event.type == SDL_EVENT_QUIT)
    {
      SDL_Quit();
      exit(0);
    }
    if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat)
      return event.key.scancode;
  }
  return 0;
}

/**
 * Wait for a key to be pressed
 *
 * Sleeps until then.
 *
 * \return Scancode of the key.
 */
static int wait_for_key(void)
{
  int key; /* scancode */

  while (!(key = key_pressed()))
    SDL_WaitEvent(NULL);
  return key;
}

/**
 * Show a picture in the window
 *
 * Turns it into the colours of a palette.
 *
 * \param[in] screen  Picture.
 * \param[in] palette Offset of the palette in the data.
 */
static void show(const u32 *screen, int palette)
{
  int       i;           /* colour */
  const u8 *p;           /* colour in the palette */
  int       value;       /* its bits */
  u32       colours[16]; /* palette as the texture has it */
  int       gun;         /* place of a gun's bits */
  int       x;           /* value of a gun, then column */
  void     *pixels;      /* pixels of the texture */
  int       pitch;       /* bytes in a row of the texture */
  int       y;           /* row */
  u32      *row;         /* start of the row */

  for (i = 0; i < 16; i++)
  {
    p          = data + palette + i * 2;
    value      = p[0] << 8 | p[1];
    colours[i] = 0xff;
    for (gun = 8; gun >= 0; gun -= 4)
    {
      x          = value >> gun & 7;
      colours[i] = colours[i] << 8 | (x ? x * 2 + 1 : 0) * 0x11;
    }
  }
  if (!SDL_LockTexture(texture, NULL, &pixels, &pitch))
    fail("Cannot draw");
  for (y = 0; y < SCR_HEIGHT; y++)
  {
    row = (u32 *)((u8 *)pixels + y * pitch);
    for (x = 0; x < SCR_WIDTH; x++)
      row[x] =
          colours[screen[y * SCR_ROW_WORDS + (x >> 3)] >> (x & 7) * 4 & 15];
  }
  SDL_UnlockTexture(texture);
  SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
  SDL_RenderClear(renderer);
  SDL_RenderTexture(renderer, texture, NULL, NULL);
  SDL_RenderPresent(renderer);
}

/**
 * Let the player choose a track
 *
 * Shows each one in turn.
 *
 * \param[in,out] track    Track.
 * \param[in]     opponent Opponent, or SCR_PRACTICE.
 * \param[in]     is_super Non-zero for the super league.
 *
 * \return                 Zero if the player wants to leave.
 */
static int choose_track(scrstate_t *state,
                        int        *track,
                        int         opponent,
                        int         is_super)
{
  int  side;   /* side from which the track is seen */
  u32 *screen; /* picture to draw in */
  int  key;    /* scancode */

  side   = 0;
  screen = pictures[scr_shown_screen(state)];
  for (;;)
  {
    scr_set_race(state, *track, opponent, is_super);
    scr_prepare_track(state);
    scr_draw_preview(state, screen, side);
    show(screen, SCR_PREVIEW_PALETTE);
    key = wait_for_key();
    if (key == SDL_SCANCODE_ESCAPE)
      return 0;
    if (key == SDL_SCANCODE_SPACE)
      return 1;
    if (key == SDL_SCANCODE_LEFT)
      side = (side + 1) & 3;
    if (key == SDL_SCANCODE_RIGHT)
      side = (side - 1) & 3;
    if (key == SDL_SCANCODE_UP)
      *track = (*track + 1) % SCR_TRACKS;
    if (key == SDL_SCANCODE_DOWN)
      *track = (*track + SCR_TRACKS - 1) % SCR_TRACKS;
  }
}

/**
 * Read the controls
 *
 * Looks at which keys are down.
 *
 * \return Bits of SCR_INPUT_ACCELERATE and the rest.
 */
static int controls(void)
{
  const bool *is_down; /* state of each key */

  is_down = SDL_GetKeyboardState(NULL);
  return (is_down[SDL_SCANCODE_UP] ? SCR_INPUT_ACCELERATE : 0) |
         (is_down[SDL_SCANCODE_DOWN] ? SCR_INPUT_BRAKE : 0) |
         (is_down[SDL_SCANCODE_LEFT] ? SCR_INPUT_LEFT : 0) |
         (is_down[SDL_SCANCODE_RIGHT] ? SCR_INPUT_RIGHT : 0) |
         (is_down[SDL_SCANCODE_SPACE] ? SCR_INPUT_BOOST : 0);
}

/**
 * Run a race
 *
 * Draws a picture after as many steps as the time since the last one needs.
 */
static void race(scrstate_t *state)
{
  Uint64 shown_at; /* time of the last picture */
  int    ticks;    /* steps to take */
  int    key;      /* scancode */
  int    i;        /* step */
  int    is_over;  /* whether the race has ended */

  scr_start_race(state);
  show(pictures[scr_shown_screen(state)], SCR_RACE_PALETTE);
  shown_at = SDL_GetTicks();
  do
  {
    while ((ticks = (SDL_GetTicks() - shown_at) / TICK) < 1)
      SDL_Delay(1);
    shown_at += ticks * TICK;
    ticks     = SDL_min(ticks, MOST_TICKS);
    key       = key_pressed();
    if (key == SDL_SCANCODE_ESCAPE)
      break;
    if (key == SDL_SCANCODE_P)
    {
      scr_show_pause(state);
      show(pictures[scr_shown_screen(state)], SCR_RACE_PALETTE);
      while (wait_for_key() != SDL_SCANCODE_P)
        ;
      shown_at = SDL_GetTicks();
    }
    for (i = 0; i < ticks; i++)
      scr_race_tick(state);
    scr_set_controls(state, controls());
    is_over = scr_race_picture(state, ticks);
    show(pictures[scr_shown_screen(state)], SCR_RACE_PALETTE);
    if (is_over)
      while ((key = wait_for_key()) != SDL_SCANCODE_SPACE &&
             key != SDL_SCANCODE_ESCAPE)
        ;
  } while (!is_over);
  scr_end_race(state);
}

/**
 * Start the game and run races until the player leaves
 *
 * Opens the window and loads the data.
 *
 * \param[in] argc Number of arguments.
 * \param[in] argv Arguments.
 *
 * \return         Exit status.
 */
int main(int argc, char **argv)
{
  int         is_practice; /* whether to race without an opponent */
  int         is_super;    /* whether to race in the super league */
  int         i;           /* argument */
  size_t      size;        /* size of the data */
  scrstate_t *state;       /* game state */
  SDL_Window *window;      /* window */
  int         track;       /* track */
  int         opponent;    /* opponent */
  int         is_leaving;  /* whether the player wants to leave */

  is_practice = is_super = 0;
  for (i = 1; i < argc; i++)
  {
    if (!SDL_strcmp(argv[i], "practice"))
      is_practice = 1;
    else if (!SDL_strcmp(argv[i], "super"))
      is_super = 1;
    else
    {
      SDL_Log("Usage: %s [practice] [super]", argv[0]);
      return 2;
    }
  }

  if (!SDL_Init(SDL_INIT_VIDEO))
    fail("Cannot start SDL");
  data = SDL_LoadFile(DATA_FILE, &size);
  if (!data || size != SCR_DATA_SIZE)
    fail("Cannot read " DATA_FILE ". Run this from the project's folder; "
         "README.md says how to make the file.");
  state = scr_create(data, SDL_rand_bits(), pictures[0], pictures[1]);
  if (!state)
    fail("Not enough memory");

  if (!SDL_CreateWindowAndRenderer("Stunt Car Racer",
                                   SCR_WIDTH * SCALE,
                                   HEIGHT * SCALE,
                                   SDL_WINDOW_RESIZABLE,
                                   &window,
                                   &renderer))
    fail("Cannot open a window");
  SDL_SetRenderLogicalPresentation(renderer,
                                   SCR_WIDTH * SCALE,
                                   HEIGHT * SCALE,
                                   SDL_LOGICAL_PRESENTATION_LETTERBOX);
  texture = SDL_CreateTexture(renderer,
                              SDL_PIXELFORMAT_ARGB8888,
                              SDL_TEXTUREACCESS_STREAMING,
                              SCR_WIDTH,
                              SCR_HEIGHT);
  if (!texture)
    fail("Cannot make a texture");
  SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST);
  track = 0;
  do
  {
    opponent   = is_practice ? SCR_PRACTICE : SDL_rand(SCR_OPPONENTS);
    is_leaving = !choose_track(state, &track, opponent, is_super);
    if (!is_leaving)
      race(state);
  } while (!is_leaving);
  scr_destroy(state);
  SDL_free(data);
  SDL_Quit();
  return 0;
}
