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
 * The host for the Archimedes.
 *
 * The game draws straight into two banks of MODE 9, whose pixels are packed as
 * the game packs them. Its 200 lines are in the middle of 256. The lines above
 * and below and the border show colour 0, as they do on an Amiga.
 *
 * In the menus, up and down choose, and space or Return accepts. Shift and
 * Escape together leave the program. Before a race, left and right turn the
 * track and space starts. In a race the cursor keys drive, space is boost, P
 * pauses and Escape gives up, which loses the race. A joystick does as well,
 * where there is one.
 */

#include <stdlib.h>
#include <string.h>

#include "StuntCarRacer/StuntCarRacer.h"

#include "swi.h"

#include "Data.h"
#include "Sound.h"

/* ----------------------------------------------------------------------- */

#define APP         "<StuntCar$Dir>."
#define DATA_FILE   APP "Data"
#define RECORDS     APP "Records"
#define LEAGUES     APP "Leagues"
#define NAME_LENGTH 8 /* of a league */

#define MODE      9
#define LINES     256
#define ROW_BYTES (SCR_ROW_WORDS * 4)
#define BANK_SIZE (LINES * ROW_BYTES)
#define TOP       ((LINES - SCR_HEIGHT) / 2) /* lines above the picture */

#define TICK 2 /* centiseconds */

/* Most ticks in one picture. If slower than this, the race slows too. */
#define MOST_TICKS 12

/* OS_Byte calls */
#define BYTE_CURSOR_KEYS  4
#define BYTE_REPEAT_DELAY 11
#define BYTE_REPEAT_RESET 12
#define BYTE_FLUSH        15
#define BYTE_VSYNC        19
#define BYTE_POINTER      106
#define BYTE_DRAWN_BANK   112
#define BYTE_SHOWN_BANK   113
#define BYTE_KEY          129
#define BYTE_MODE         135
#define BYTE_ESCAPE       229

/* OS_File calls */
#define FILE_INFORMATION 5
#define FILE_CREATE_DIR  8
#define FILE_SAVE        10
#define FILE_LOAD        16
#define FILE_TYPE_DATA   0xffd

/* VDU variables */
#define VDU_SCREEN_START 148
#define VDU_SCREEN_SIZE  150

/* Keys, as INKEY with a negative number has them */
#define KEY_SHIFT  (-1)
#define KEY_P      (-56)
#define KEY_SPACE  (-99)
#define KEY_ESCAPE (-113)
#define KEY_LEFT   (-26)
#define KEY_DOWN   (-42)
#define KEY_UP     (-58)
#define KEY_RIGHT  (-122)

/* Characters from the keyboard */
#define CHAR_RETURN 13
#define CHAR_ESCAPE 27
#define CHAR_DELETE 127
#define CHAR_LEFT   0x88
#define CHAR_RIGHT  0x89
#define CHAR_DOWN   0x8a
#define CHAR_UP     0x8b

#define STICK_MOVED 64 /* how far of 127 */

#define EVENT_QUIT (-1) /* beside the events of the menus */

static u32 *pictures[2];
static int  shown;       /* picture on the screen */
static u16  colours[16]; /* as the game has them */
static int  shown_palette;

/* ----------------------------------------------------------------------- */

/**
 * Call OS_Byte
 *
 * Errors are not expected.
 *
 * \param[in] a Call.
 * \param[in] x First parameter.
 * \param[in] y Second parameter.
 *
 * \return      Results, the first in bits 0 to 7 and the second in bits 8 to
 *              15.
 */
static int osbyte(int a, int x, int y)
{
  swi_regs regs; /* registers */

  memset(&regs, 0, sizeof(regs));
  regs.r[0] = a;
  regs.r[1] = x;
  regs.r[2] = y;
  SWI(OS_Byte, &regs);
  return (regs.r[1] & 0xff) | (regs.r[2] & 0xff) << 8;
}

/**
 * Send bytes to the VDU drivers
 *
 * These can be control codes or text.
 *
 * \param[in] bytes  Bytes.
 * \param[in] length Number of them.
 */
static void vdu(const char *bytes, int length)
{
  swi_regs regs; /* registers */

  memset(&regs, 0, sizeof(regs));
  while (length--)
  {
    regs.r[0] = *bytes++;
    SWI(OS_WriteC, &regs);
  }
}

/**
 * Read the clock
 *
 * It started when the computer did.
 *
 * \return Centiseconds.
 */
static int now(void)
{
  swi_regs regs; /* registers */

  memset(&regs, 0, sizeof(regs));
  SWI(OS_ReadMonotonicTime, &regs);
  return regs.r[0];
}

/**
 * Read a VDU variable
 *
 * Calls OS_ReadVduVariables for one of them.
 *
 * \param[in] number Variable.
 *
 * \return           Value.
 */
static int vdu_variable(int number)
{
  int      wanted[2]; /* variable and the end of the list */
  int      value;     /* result */
  swi_regs regs;      /* registers */

  wanted[0] = number;
  wanted[1] = -1;
  value     = 0;
  memset(&regs, 0, sizeof(regs));
  regs.r[0] = (int)wanted;
  regs.r[1] = (int)&value;
  SWI(OS_ReadVduVariables, &regs);
  return value;
}

/**
 * Change how much memory the screen has
 *
 * RISC OS may not have as much as we ask for.
 *
 * \param[in] change Bytes more, or less if negative.
 */
static void resize_screen(int change)
{
  swi_regs regs; /* registers */

  memset(&regs, 0, sizeof(regs));
  regs.r[0] = 2; /* the screen's area */
  regs.r[1] = change;
  SWI(OS_ChangeDynamicArea, &regs);
}

/* ----------------------------------------------------------------------- */

/**
 * Load a file
 *
 * It must have exactly the right size.
 *
 * \param[in]  name  Name.
 * \param[out] block Where to put it.
 * \param[in]  size  Bytes expected.
 *
 * \return           Non-zero if it worked.
 */
static int load(const char *name, void *block, int size)
{
  swi_regs regs; /* registers */

  memset(&regs, 0, sizeof(regs));
  regs.r[0] = FILE_INFORMATION;
  regs.r[1] = (int)name;
  if (SWI(OS_File, &regs) || regs.r[0] != 1 || regs.r[4] != size)
    return 0;
  regs.r[0] = FILE_LOAD;
  regs.r[1] = (int)name;
  regs.r[2] = (int)block;
  regs.r[3] = 0; /* not at the file's own address */
  return !SWI(OS_File, &regs);
}

/**
 * Save a file
 *
 * Takes the place of an old one.
 *
 * \param[in] name  Name.
 * \param[in] block What to save.
 * \param[in] size  Bytes.
 *
 * \return          Non-zero if it worked.
 */
static int save(const char *name, const void *block, int size)
{
  swi_regs regs; /* registers */

  memset(&regs, 0, sizeof(regs));
  regs.r[0] = FILE_SAVE;
  regs.r[1] = (int)name;
  regs.r[2] = FILE_TYPE_DATA;
  regs.r[4] = (int)block;
  regs.r[5] = (int)block + size;
  return !SWI(OS_File, &regs);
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
  char        path[sizeof(LEAGUES) + 1 + NAME_LENGTH]; /* name of the file */
  const char *name;                                    /* what was typed */
  char       *p;                                       /* end of the path */
  swi_regs    regs;                                    /* registers */
  u8          block[SCR_SAVE_SIZE];                    /* the file */
  int         is_good;                                 /* it worked */

  memcpy(path, LEAGUES ".", sizeof(LEAGUES));
  name = scr_menu_file_name(state);
  p    = path + sizeof(LEAGUES);
  while (*name && p < path + sizeof(path) - 1)
    *p++ = *name++;
  *p = '\0';

  if (is_saving)
  {
    memset(&regs, 0, sizeof(regs));
    regs.r[0] = FILE_CREATE_DIR;
    regs.r[1] = (int)LEAGUES;
    SWI(OS_File, &regs);
    scr_save(state, block);
    is_good = save(path, block, sizeof(block));
  }
  else
    is_good = load(path, block, sizeof(block)) && scr_load(state, block);
  return is_good ? SCR_MENU_DONE : SCR_MENU_FAILED;
}

/* ----------------------------------------------------------------------- */

/**
 * Play a sample
 *
 * The game calls this.
 *
 * \param[in] number SCR_SAMPLE_* sound.
 */
void scr_play_sample(scrstate_t *state, int number)
{
  if (number == SCR_SAMPLE_ENGINE)
    sound_set_engine(scr_engine_period(state));
  sound_play(number);
}

/* ----------------------------------------------------------------------- */

/**
 * Find whether a key is down
 *
 * The keyboard buffer does not matter.
 *
 * \param[in] key KEY_* number.
 *
 * \return        Non-zero if it is down.
 */
static int is_down(int key)
{
  return (osbyte(BYTE_KEY, key & 0xff, 0xff) & 0xff) == 0xff;
}

/**
 * Read the joystick
 *
 * Many machines have none, and RISC OS then does not know the call.
 *
 * \return Bits of SCR_INPUT_ACCELERATE and the rest.
 */
static int read_joystick(void)
{
  swi_regs regs; /* registers */
  int      y;    /* forward is positive */
  int      x;    /* right is positive */

  memset(&regs, 0, sizeof(regs));
  if (SWI(Joystick_Read, &regs))
    return 0;
  y = (signed char)regs.r[0];
  x = (signed char)(regs.r[0] >> 8);
  return (y > STICK_MOVED ? SCR_INPUT_ACCELERATE : 0) |
         (y < -STICK_MOVED ? SCR_INPUT_BRAKE : 0) |
         (x < -STICK_MOVED ? SCR_INPUT_LEFT : 0) |
         (x > STICK_MOVED ? SCR_INPUT_RIGHT : 0) |
         (regs.r[0] & 0xff0000 ? SCR_INPUT_BOOST : 0);
}

/**
 * Read the controls
 *
 * Looks at which keys are down, and at the joystick.
 *
 * \return Bits of SCR_INPUT_ACCELERATE and the rest.
 */
static int controls(void)
{
  return read_joystick() | (is_down(KEY_UP) ? SCR_INPUT_ACCELERATE : 0) |
         (is_down(KEY_DOWN) ? SCR_INPUT_BRAKE : 0) |
         (is_down(KEY_LEFT) ? SCR_INPUT_LEFT : 0) |
         (is_down(KEY_RIGHT) ? SCR_INPUT_RIGHT : 0) |
         (is_down(KEY_SPACE) ? SCR_INPUT_BOOST : 0);
}

/**
 * Forget keys pressed before now
 *
 * Empties the keyboard buffer.
 */
static void flush_keys(void)
{
  osbyte(BYTE_FLUSH, 1, 0);
}

/**
 * Wait for a key to be pressed
 *
 * Moving the joystick gives the same characters as the cursor keys, and its
 * button gives a space.
 *
 * \return Character.
 */
static int wait_for_key(void)
{
  int old_stick; /* joystick when last read */
  int key;       /* character, or more if there is none */
  int stick;     /* joystick now */
  int moved;     /* what is new */

  old_stick = ~0;
  for (;;)
  {
    osbyte(BYTE_VSYNC, 0, 0);
    key = osbyte(BYTE_KEY, 0, 0);
    if (key < 0x100)
      return key;
    stick     = read_joystick();
    moved     = stick & ~old_stick;
    old_stick = stick;
    if (moved & SCR_INPUT_ACCELERATE)
      return CHAR_UP;
    if (moved & SCR_INPUT_BRAKE)
      return CHAR_DOWN;
    if (moved & SCR_INPUT_LEFT)
      return CHAR_LEFT;
    if (moved & SCR_INPUT_RIGHT)
      return CHAR_RIGHT;
    if (moved & SCR_INPUT_BOOST)
      return ' ';
  }
}

/* ----------------------------------------------------------------------- */

/**
 * Give the hardware the colours as they are now
 *
 * Widens each gun from three bits to four. The border has colour 0.
 */
static void set_colours(void)
{
  int  i;        /* colour, and then the border */
  int  colour;   /* as the game has it */
  int  gun;      /* red, green, then blue */
  int  value;    /* of the gun */
  char codes[6]; /* VDU 19 */

  for (i = 0; i <= 16; i++)
  {
    colour   = colours[i & 15];
    codes[0] = 19;
    codes[1] = i & 15;
    codes[2] = i < 16 ? 16 : 24;
    for (gun = 0; gun < 3; gun++)
    {
      value          = colour >> (8 - gun * 4) & 7;
      codes[3 + gun] = (value ? value * 2 + 1 : 0) * 0x11;
    }
    vdu(codes, sizeof(codes));
  }
}

/**
 * Fade the picture out or in
 *
 * Does nothing if the palette is the one in use.
 *
 * \param[in] palette Offset of the new palette in the data.
 * \param[in] is_out  Non-zero to fade out.
 */
static void fade(int palette, int is_out)
{
  if (palette == shown_palette)
    return;
  while (scr_fade(colours, palette, is_out))
  {
    osbyte(BYTE_VSYNC, 0, 0);
    osbyte(BYTE_VSYNC, 0, 0);
    set_colours();
  }
  if (!is_out)
    shown_palette = palette;
}

/**
 * Show a picture
 *
 * Waits until it is on the screen, so that the game can draw in the other.
 *
 * \param[in] picture 0 or 1.
 */
static void show(int picture)
{
  shown = picture;
  osbyte(BYTE_SHOWN_BANK, picture + 1, 0);
  osbyte(BYTE_VSYNC, 0, 0);
}

/**
 * Show a picture, and fade to it if its palette is new
 *
 * The old picture must still be on the screen.
 *
 * \param[in] picture 0 or 1.
 * \param[in] palette Offset of its palette in the data.
 */
static void change(int picture, int palette)
{
  fade(palette, 1);
  show(picture);
  fade(palette, 0);
}

/* ----------------------------------------------------------------------- */

/**
 * Show the track before a race
 *
 * The player can turn it.
 */
static void preview(scrstate_t *state)
{
  int side; /* side from which the track is seen */
  int key;  /* character */

  side = 0;
  scr_prepare_track(state);
  do
  {
    scr_draw_preview(state, pictures[shown ^ 1], side);
    change(shown ^ 1, SCR_PREVIEW_PALETTE);
    key = wait_for_key();
    if (key == CHAR_LEFT)
      side = (side + 1) & 3;
    if (key == CHAR_RIGHT)
      side = (side - 1) & 3;
  } while (key != ' ' && key != CHAR_RETURN);
}

/**
 * Wait until P is pressed again
 *
 * It is down at first.
 */
static void pause(void)
{
  while (is_down(KEY_P))
    ;
  while (!is_down(KEY_P))
    ;
  while (is_down(KEY_P))
    ;
}

/**
 * Run a race
 *
 * Draws a picture after as many steps as the time since the last one needs.
 */
static void race(scrstate_t *state)
{
  int shown_at; /* time of the last picture */
  int ticks;    /* steps to take */
  int i;        /* step */
  int is_over;  /* whether the race has ended */
  int key;      /* character */

  /* This draws in both pictures. */
  fade(SCR_RACE_PALETTE, 1);
  scr_start_race(state);
  change(scr_shown_screen(state), SCR_RACE_PALETTE);
  shown_at = now();
  is_over  = 0;
  while (!is_over && !is_down(KEY_ESCAPE))
  {
    if (is_down(KEY_P))
    {
      sound_silence();
      scr_show_pause(state);
      pause();
      scr_play_sample(state, SCR_SAMPLE_ENGINE);
      shown_at = now();
    }
    while ((ticks = (now() - shown_at) / TICK) < 1)
      ;
    shown_at += ticks * TICK;
    if (ticks > MOST_TICKS)
      ticks = MOST_TICKS;
    for (i = 0; i < ticks; i++)
      scr_race_tick(state);
    sound_set_engine(scr_engine_period(state));
    scr_set_controls(state, controls());
    is_over = scr_race_picture(state, ticks);
    show(scr_shown_screen(state));
  }
  sound_silence();
  flush_keys();
  if (is_over)
    while ((key = wait_for_key()) != ' ' && key != CHAR_ESCAPE)
      ;
  scr_end_race(state);
}

/* ----------------------------------------------------------------------- */

/**
 * Wait for what the player does in the menus
 *
 * Characters pass as they are. Other keys become events or nothing.
 *
 * \return Event for the menus, or EVENT_QUIT.
 */
static int menu_event(void)
{
  int key; /* character */

  key = wait_for_key();
  switch (key)
  {
  case CHAR_UP:
    return SCR_MENU_UP;
  case CHAR_DOWN:
    return SCR_MENU_DOWN;
  case CHAR_DELETE:
    return SCR_MENU_DELETE;
  case CHAR_ESCAPE:
    return is_down(KEY_SHIFT) ? EVENT_QUIT : 0;
  }
  return key < 0x80 ? key : 0;
}

/**
 * Show the title until a key is pressed
 *
 * Does nothing if the data file has none: its palette is then all zeros.
 *
 * \param[in] data The original program's data.
 */
static void title(const scrstate_t *state, const u8 *data)
{
  int i; /* byte of the palette */

  for (i = 0; i < 32 && !data[SCR_TITLE_PALETTE + i]; i++)
    ;
  if (i == 32)
    return;
  scr_draw_title(pictures[scr_shown_screen(state)]);
  change(scr_shown_screen(state), SCR_TITLE_PALETTE);
  wait_for_key();
}

/**
 * Do what the menus ask, until the player leaves
 *
 * Loads the records first, if there are any.
 */
static void run(scrstate_t *state)
{
  u8  records[SCR_RECORDS_SIZE]; /* file of records */
  int answer;                    /* what the menus ask */
  int event;                     /* what the player does */

  if (load(RECORDS, records, sizeof(records)))
    scr_load_records(state, records);
  answer = scr_menu_start(state);
  for (;;)
    switch (answer)
    {
    case SCR_MENU_SHOW:
    case SCR_MENU_FADE:
      change(scr_shown_screen(state), scr_menu_palette(state));
      answer = SCR_MENU_WAIT;
      break;
    case SCR_MENU_RACE:
      preview(state);
      race(state);
      answer = scr_menu(state, SCR_MENU_RACED);
      /* A disc that is full or protected must not stop the game. */
      scr_save_records(state, records);
      save(RECORDS, records, sizeof(records));
      break;
    case SCR_MENU_LOAD:
    case SCR_MENU_SAVE:
      answer = scr_menu(state, transfer_league(state, answer == SCR_MENU_SAVE));
      break;
    default:
      event = menu_event();
      if (event == EVENT_QUIT)
        return;
      answer = scr_menu(state, event);
      break;
    }
}

/* ----------------------------------------------------------------------- */

/**
 * Print an error
 *
 * Moves to a new line after it.
 *
 * \param[in] text   Message.
 * \param[in] length Its length.
 *
 * \return           Exit status of the program.
 */
static int fail(const char *text, int length)
{
  vdu(text, length);
  vdu("\n\r", 2);
  return 1;
}

#define FAIL(text) fail(text, sizeof(text) - 1)

/**
 * Start the game
 *
 * Loads the data, sets up the machine, and puts it back at the end.
 *
 * \return Exit status.
 */
int main(void)
{
  static const char hide_cursor[] = {23, 1, 0, 0, 0, 0, 0, 0, 0, 0};

  u8         *data;     /* the original program's data */
  int         old_mode; /* screen mode at the start */
  int         added;    /* bytes that the screen has gained */
  int         i;        /* bank */
  scrstate_t *state;    /* game state */
  char        codes[2]; /* VDU 22 */

  data = malloc(SCR_FULL_SIZE);
  if (!data)
    return FAIL("Stunt Car Racer needs more memory");
  if (!data_load(DATA_FILE, data))
    return FAIL("Stunt Car Racer cannot load its Data file: see ReadMe");

  old_mode = osbyte(BYTE_MODE, 0, 0) >> 8;
  added    = 2 * BANK_SIZE - vdu_variable(VDU_SCREEN_SIZE);
  if (added < 0)
    added = 0;
  if (added)
    resize_screen(added);
  if (vdu_variable(VDU_SCREEN_SIZE) < 2 * BANK_SIZE)
    return FAIL("Stunt Car Racer needs 80K of screen memory");

  codes[0] = 22;
  codes[1] = MODE;
  vdu(codes, sizeof(codes));
  vdu(hide_cursor, sizeof(hide_cursor));
  osbyte(BYTE_POINTER, 0, 0);
  set_colours(); /* all black */
  for (i = 0; i < 2; i++)
  {
    osbyte(BYTE_DRAWN_BANK, i + 1, 0);
    pictures[i] = (u32 *)(vdu_variable(VDU_SCREEN_START) + TOP * ROW_BYTES);
    memset(pictures[i] - TOP * SCR_ROW_WORDS, 0, BANK_SIZE);
  }
  osbyte(BYTE_CURSOR_KEYS, 1, 0);
  osbyte(BYTE_ESCAPE, 1, 0);
  osbyte(BYTE_REPEAT_DELAY, 0, 0);
  flush_keys();

  state = scr_create(data, now(), pictures[0], pictures[1]);
  if (state)
  {
    sound_start(data);
    title(state, data);
    run(state);
    sound_finish();
  }

  flush_keys();
  osbyte(BYTE_REPEAT_RESET, 0, 0);
  osbyte(BYTE_ESCAPE, 0, 0);
  osbyte(BYTE_CURSOR_KEYS, 0, 0);
  osbyte(BYTE_DRAWN_BANK, 1, 0);
  osbyte(BYTE_SHOWN_BANK, 1, 0);
  codes[1] = old_mode;
  vdu(codes, sizeof(codes));
  if (added)
    resize_screen(-added);
  return state ? 0 : FAIL("Stunt Car Racer needs more memory");
}
