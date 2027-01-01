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
 * A small host for the Mac: the whole game.
 *
 * It reads data/game.decrypted, and keeps leagues and records in the folder
 * that the system gives it. In the menus, up and down choose and space or
 * Return accepts. Before a race, left and right turn the track and space
 * starts. In a race the arrow keys drive, space is boost, P pauses and Escape
 * gives up, which loses the race.
 *
 * SDL asks for sound in a thread of its own. SDL_LockAudioStream() keeps that
 * thread away while the game changes what plays.
 */

#include <stdlib.h>
#include <SDL3/SDL.h>

#include "StuntCarRacer/StuntCarRacer.h"

/* ----------------------------------------------------------------------- */

#define DATA_FILE "data/game.decrypted"
#define TICK      20 /* milliseconds */
#define SCALE     3
#define FADE_TIME 40 /* milliseconds for a step */
#define PATH_SIZE 1024

/* Most ticks in one picture. If slower than this, the race slows too. */
#define MOST_TICKS 12

/* Height of 200 lines on a PAL television, in pixels as wide as they are
 * high. */
#define HEIGHT 213

#define CHANNELS    4
#define SOUND_RATE  48000
#define SOUND_BLOCK 256 /* frames that we mix at once */

/**
 * One of the Amiga's channels.
 */
typedef struct channel
{
  const u8 *bytes;     /* the sample, unsigned */
  double    position;  /* in it */
  int       length;    /* of it, or 0 when silent */
  double    step;      /* for each frame */
  double    next_step; /* to use when the sample repeats, or 0 to stop */
  int       volume;    /* 0 to 64 */
} channel_t;

static channel_t        channels[CHANNELS];
static double           engine_step;
static SDL_AudioStream *stream; /* NULL if there is no sound */
static const u8        *data;
static u32              pictures[2][SCR_HEIGHT * SCR_ROW_WORDS];
static u32              last[SCR_HEIGHT * SCR_ROW_WORDS]; /* picture shown */
static u16              colours[16];                      /* as it has them */
static int              shown_palette;                    /* offset of them */
static char            *folder;                           /* for files */
static SDL_Renderer    *renderer;
static SDL_Texture     *texture;

/**
 * Mix sound
 *
 * SDL calls this in the sound thread when it needs more.
 *
 * \param[in] context    Not used.
 * \param[in] to         Stream to fill.
 * \param[in] additional Bytes needed now.
 * \param[in] total      Bytes needed in all, not used.
 */
static void mix(void *context, SDL_AudioStream *to, int additional, int total)
{
  Sint16     block[SOUND_BLOCK][2]; /* left and right */
  int        i;                     /* frame */
  int        c;                     /* channel */
  channel_t *channel;               /* the same */

  (void)context;
  (void)total;
  for (; additional > 0; additional -= sizeof(block))
  {
    SDL_zeroa(block);
    for (c = 0; c < CHANNELS; c++)
    {
      channel = &channels[c];
      for (i = 0; i < SOUND_BLOCK && channel->length; i++)
      {
        block[i][c == 1 || c == 2] +=
            (channel->bytes[(int)channel->position] - 128) * channel->volume;
        channel->position += channel->step;
        if (channel->position < channel->length)
          continue;
        channel->position -= channel->length;
        channel->step      = channel->next_step;
        if (!channel->step)
          channel->length = 0;
      }
    }
    SDL_PutAudioStreamData(to, block, sizeof(block));
  }
}

/**
 * Change the pitch of the engine
 *
 * It changes when the sample next repeats, as on the Amiga.
 */
static void set_engine(const scrstate_t *state)
{
  SDL_LockAudioStream(stream);
  engine_step =
      (double)SCR_ENGINE_CLOCK / SOUND_RATE / scr_engine_period(state);
  channels[0].next_step = engine_step;
  SDL_UnlockAudioStream(stream);
}

/**
 * disableAudio: Stop all sounds
 *
 * The engine is silent until it is played again.
 */
static void silence(void)
{
  SDL_LockAudioStream(stream);
  SDL_zeroa(channels);
  SDL_UnlockAudioStream(stream);
}

/**
 * Play a sample
 *
 * The game calls this. The sample takes the place of any other in its channel.
 *
 * \param[in] number SCR_SAMPLE_* sound.
 */
void scr_play_sample(scrstate_t *state, int number)
{
  scr_sample_t sample;    /* what the game says of it */
  channel_t   *channel;   /* where it plays */
  int          is_engine; /* it repeats */

  scr_get_sample(data, number, &sample);
  set_engine(state);
  channel   = &channels[sample.channel];
  is_engine = number == SCR_SAMPLE_ENGINE;
  SDL_LockAudioStream(stream);
  channel->bytes    = data + sample.start;
  channel->position = 0;
  channel->length   = sample.length;
  channel->step = is_engine
                      ? engine_step
                      : (double)SCR_SOUND_CLOCK / SOUND_RATE / sample.period;
  channel->next_step = is_engine ? engine_step : 0;
  channel->volume    = sample.volume;
  SDL_UnlockAudioStream(stream);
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
 * \return Keycode, a capital if shift is down, or 0 if there is none.
 */
static int key_pressed(void)
{
  SDL_Event event; /* next event */
  int       key;   /* keycode */

  while (SDL_PollEvent(&event))
  {
    if (event.type == SDL_EVENT_QUIT)
    {
      SDL_Quit();
      exit(0);
    }
    if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat)
    {
      key = event.key.key;
      return event.key.mod & (SDL_KMOD_SHIFT | SDL_KMOD_CAPS) && key < 0x80
                 ? SDL_toupper(key)
                 : key;
    }
  }
  return 0;
}

/**
 * Wait for a key to be pressed
 *
 * Sleeps until then.
 *
 * \return Keycode, as from key_pressed().
 */
static int wait_for_key(void)
{
  int key; /* keycode */

  while (!(key = key_pressed()))
    SDL_WaitEvent(NULL);
  return key;
}

/**
 * Show a picture in the window
 *
 * Uses the colours as they are now.
 *
 * \param[in] screen Picture.
 */
static void show(const u32 *screen)
{
  int   i;         /* colour */
  u32   pixel[16]; /* colours as the texture has them */
  int   gun;       /* place of a gun's bits */
  int   x;         /* value of a gun, then column */
  void *pixels;    /* pixels of the texture */
  int   pitch;     /* bytes in a row of the texture */
  int   y;         /* row */
  u32  *row;       /* start of the row */

  for (i = 0; i < 16; i++)
  {
    pixel[i] = 0xff;
    for (gun = 8; gun >= 0; gun -= 4)
    {
      x        = colours[i] >> gun & 7;
      pixel[i] = pixel[i] << 8 | (x ? x * 2 + 1 : 0) * 0x11;
    }
  }
  if (!SDL_LockTexture(texture, NULL, &pixels, &pitch))
    fail("Cannot draw");
  for (y = 0; y < SCR_HEIGHT; y++)
  {
    row = (u32 *)((u8 *)pixels + y * pitch);
    for (x = 0; x < SCR_WIDTH; x++)
      row[x] = pixel[screen[y * SCR_ROW_WORDS + (x >> 3)] >> (x & 7) * 4 & 15];
  }
  SDL_UnlockTexture(texture);
  SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
  SDL_RenderClear(renderer);
  SDL_RenderTexture(renderer, texture, NULL, NULL);
  SDL_RenderPresent(renderer);
}

/**
 * Show a picture, and fade to it if its palette is new
 *
 * Keeps a copy, because the game may draw over a picture before it fades out.
 *
 * \param[in] screen  Picture.
 * \param[in] palette Offset of its palette in the data.
 */
static void change(const u32 *screen, int palette)
{
  if (palette != shown_palette)
  {
    while (scr_fade(colours, palette, 1))
    {
      show(last);
      SDL_Delay(FADE_TIME);
    }
    while (scr_fade(colours, palette, 0))
    {
      show(screen);
      SDL_Delay(FADE_TIME);
    }
    shown_palette = palette;
  }
  show(screen);
  SDL_memcpy(last, screen, sizeof(last));
}

/**
 * Show the track before a race
 *
 * The player can turn it.
 */
static void preview(scrstate_t *state)
{
  int  side;   /* side from which the track is seen */
  u32 *screen; /* picture to draw in */
  int  key;    /* keycode */

  side   = 0;
  screen = pictures[scr_shown_screen(state)];
  scr_prepare_track(state);
  do
  {
    scr_draw_preview(state, screen, side);
    change(screen, SCR_PREVIEW_PALETTE);
    key = wait_for_key();
    if (key == SDLK_LEFT)
      side = (side + 1) & 3;
    if (key == SDLK_RIGHT)
      side = (side - 1) & 3;
  } while (key != SDLK_SPACE && key != SDLK_RETURN);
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
  int    key;      /* keycode */
  int    i;        /* step */
  int    is_over;  /* whether the race has ended */

  scr_start_race(state);
  change(pictures[scr_shown_screen(state)], SCR_RACE_PALETTE);
  shown_at = SDL_GetTicks();
  is_over  = 0;
  do
  {
    while ((ticks = (SDL_GetTicks() - shown_at) / TICK) < 1)
      SDL_Delay(1);
    shown_at += ticks * TICK;
    ticks     = SDL_min(ticks, MOST_TICKS);
    key       = key_pressed();
    if (key == SDLK_ESCAPE)
      break;
    if (SDL_tolower(key) == SDLK_P)
    {
      silence();
      scr_show_pause(state);
      change(pictures[scr_shown_screen(state)], SCR_RACE_PALETTE);
      while (SDL_tolower(wait_for_key()) != SDLK_P)
        ;
      scr_play_sample(state, SCR_SAMPLE_ENGINE);
      shown_at = SDL_GetTicks();
    }
    for (i = 0; i < ticks; i++)
      scr_race_tick(state);
    set_engine(state);
    scr_set_controls(state, controls());
    is_over = scr_race_picture(state, ticks);
    change(pictures[scr_shown_screen(state)], SCR_RACE_PALETTE);
  } while (!is_over);
  silence();
  if (is_over)
    while ((key = wait_for_key()) != SDLK_SPACE && key != SDLK_ESCAPE)
      ;
  scr_end_race(state);
}

/**
 * Load or save a file
 *
 * Loading needs a file of exactly the right size.
 *
 * \param[in]     name      Name within the folder, without its ending.
 * \param[in]     ending    Ending.
 * \param[in]     is_saving Non-zero to save.
 * \param[in,out] block     Bytes of the file.
 * \param[in]     size      Number of them.
 *
 * \return                  Non-zero if it worked.
 */
static int transfer(
    const char *name, const char *ending, int is_saving, u8 *block, size_t size)
{
  char   path[PATH_SIZE]; /* name of the file */
  void  *bytes;           /* what is in it */
  size_t length;          /* number of them */
  int    is_good;         /* the file has the right size */

  if (!folder ||
      SDL_snprintf(path, PATH_SIZE, "%s%s%s", folder, name, ending) >=
          PATH_SIZE)
    return 0;
  if (is_saving)
    return SDL_SaveFile(path, block, size);
  bytes   = SDL_LoadFile(path, &length);
  is_good = bytes && length == size;
  if (is_good)
    SDL_memcpy(block, bytes, size);
  SDL_free(bytes);
  return is_good;
}

/**
 * Load or save the league with the name that the player typed
 *
 * The game checks what is in the file.
 *
 * \param[in] is_saving Non-zero to save.
 *
 * \return              Event for the menus.
 */
static int transfer_league(scrstate_t *state, int is_saving)
{
  u8  block[SCR_SAVE_SIZE]; /* the file */
  int is_good;              /* it worked */

  if (is_saving)
    scr_save(state, block);
  is_good = transfer(
      scr_menu_file_name(state), ".league", is_saving, block, sizeof(block));
  if (is_good && !is_saving)
    is_good = scr_load(state, block);
  return is_good ? SCR_MENU_DONE : SCR_MENU_FAILED;
}

/**
 * Wait for what the player does in the menus
 *
 * Characters pass as they are. Other keys become events or nothing.
 *
 * \return Event for the menus.
 */
static int menu_event(void)
{
  int key; /* keycode */

  key = wait_for_key();
  switch (key)
  {
  case SDLK_UP:
    return SCR_MENU_UP;
  case SDLK_DOWN:
    return SCR_MENU_DOWN;
  case SDLK_KP_ENTER:
    return SCR_MENU_RETURN;
  }
  return key < 0x80 ? key : 0;
}

/**
 * Do what the menus ask, until the player closes the window
 *
 * Does not return.
 */
static void run(scrstate_t *state)
{
  u8  records[SCR_RECORDS_SIZE]; /* file of records */
  int answer;                    /* what the menus ask */

  if (transfer("records", "", 0, records, sizeof(records)))
    scr_load_records(state, records);
  answer = scr_menu_start(state);
  for (;;)
    switch (answer)
    {
    case SCR_MENU_SHOW:
    case SCR_MENU_FADE:
      change(pictures[scr_shown_screen(state)], scr_menu_palette(state));
      answer = SCR_MENU_WAIT;
      break;
    case SCR_MENU_RACE:
      preview(state);
      race(state);
      answer = scr_menu(state, SCR_MENU_RACED);
      scr_save_records(state, records);
      if (!transfer("records", "", 1, records, sizeof(records)))
        SDL_Log("Cannot save the records: %s", SDL_GetError());
      break;
    case SCR_MENU_LOAD:
    case SCR_MENU_SAVE:
      answer = scr_menu(state, transfer_league(state, answer == SCR_MENU_SAVE));
      break;
    default:
      answer = scr_menu(state, menu_event());
      break;
    }
}

/**
 * Start the game
 *
 * Opens the window and loads the data.
 *
 * \param[in] argc Number of arguments, not used.
 * \param[in] argv Arguments, not used.
 *
 * \return         Exit status.
 */
int main(int argc, char **argv)
{
  static const SDL_AudioSpec sound = {SDL_AUDIO_S16, 2, SOUND_RATE};

  size_t      size;   /* size of the data */
  scrstate_t *state;  /* game state */
  SDL_Window *window; /* window */

  (void)argc;
  (void)argv;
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
  folder = SDL_GetPrefPath("", "StuntCarRacer");
  /* The game plays in silence if this fails. */
  if (SDL_InitSubSystem(SDL_INIT_AUDIO))
    stream = SDL_OpenAudioDeviceStream(
        SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &sound, mix, NULL);
  if (stream)
    SDL_ResumeAudioStreamDevice(stream);
  else
    SDL_Log("No sound: %s", SDL_GetError());
  run(state);
  return 0;
}
