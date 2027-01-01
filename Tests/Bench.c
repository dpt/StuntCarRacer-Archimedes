/**
 * Bench.c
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
 * Drive a fixed course on every track, and give for each a checksum of the
 * pictures and the time taken. The Mac and the ARM2 must give the same
 * checksums, so this checks the assembler as well as its speed.
 *
 * Each line of the result is TRACK CHECKSUM TIME, in hexadecimal. The time is
 * in centiseconds, and 0 on the Mac.
 */

#include <stdlib.h>
#include <string.h>

#include "StuntCarRacer/StuntCarRacer.h"

#ifdef __ARM_ARCH_2__
#include "swi.h"
#else
#include <stdio.h>
#endif

/* ----------------------------------------------------------------------- */

#define PICTURES 48 /* for each track */
#define TICKS    3  /* for each picture */
#define CHECKED  8  /* one picture in this many goes into the checksum */
#define WORDS    (SCR_HEIGHT * SCR_ROW_WORDS)
#define LINE     17 /* characters in a line of the result */

static u32 screens[2][WORDS];

#ifdef __ARM_ARCH_2__

static int load(u8 *data)
{
  swi_regs regs;

  memset(&regs, 0, sizeof(regs));
  regs.r[0] = 16;
  regs.r[1] = (int)"<StuntCar$Dir>.Data";
  regs.r[2] = (int)data;
  return !SWI(OS_File, &regs);
}

static void save(const char *text, int length)
{
  swi_regs regs;

  memset(&regs, 0, sizeof(regs));
  regs.r[0] = 10;
  regs.r[1] = (int)"<StuntCar$Dir>.BenchOut";
  regs.r[2] = 0xfff;
  regs.r[4] = (int)text;
  regs.r[5] = (int)text + length;
  SWI(OS_File, &regs);
}

static int now(void)
{
  swi_regs regs;

  memset(&regs, 0, sizeof(regs));
  SWI(OS_ReadMonotonicTime, &regs);
  return regs.r[0];
}

/* The screen's fetches slow the processor, so use the game's mode. */
static void set_mode(void)
{
  swi_regs regs;

  memset(&regs, 0, sizeof(regs));
  regs.r[0] = 22;
  SWI(OS_WriteC, &regs);
  regs.r[0] = 9;
  SWI(OS_WriteC, &regs);
}

#else

static int load(u8 *data)
{
  FILE  *file;
  size_t size;

  file = fopen("data/game.decrypted", "rb");
  if (!file)
    return 0;
  size = fread(data, 1, SCR_DATA_SIZE, file);
  fclose(file);
  return size == SCR_DATA_SIZE;
}

static void save(const char *text, int length)
{
  fwrite(text, 1, length, stdout);
}

static int now(void)
{
  return 0;
}

static void set_mode(void)
{
}

#endif

void scr_play_sample(scrstate_t *state, int number)
{
  (void)state;
  (void)number;
}

static char *write_hex(char *to, u32 value, int digits, char end)
{
  while (digits--)
    *to++ = "0123456789abcdef"[(value >> (digits * 4)) & 15];
  *to++ = end;
  return to;
}

static u32 checksum(u32 sum, const u32 *words)
{
  int i;

  for (i = 0; i < WORDS; i++)
    sum = ((sum << 5) | (sum >> 27)) + words[i];
  return sum;
}

int main(void)
{
  u8         *data;
  scrstate_t *state;
  char        text[SCR_TRACKS * LINE];
  char       *end;
  int         track;
  u32         sum;
  int         start;
  int         picture;
  int         tick;
  int         controls;

  data = malloc(SCR_DATA_SIZE);
  if (!data || !load(data))
    return 1;
  state = scr_create(data, 1, screens[0], screens[1]);
  if (!state)
    return 1;
  set_mode();

  end = text;
  for (track = 0; track < SCR_TRACKS; track++)
  {
    scr_set_race(state, track, track, 0);
    scr_prepare_track(state);
    scr_start_race(state);
    sum   = 0;
    start = now();
    for (picture = 0; picture < PICTURES; picture++)
    {
      for (tick = 0; tick < TICKS; tick++)
        scr_race_tick(state);
      controls = SCR_INPUT_ACCELERATE | SCR_INPUT_BOOST;
      if (picture % 16 == 8)
        controls |= picture & 16 ? SCR_INPUT_LEFT : SCR_INPUT_RIGHT;
      scr_set_controls(state, controls);
      scr_race_picture(state, TICKS);
      if (picture % CHECKED == 0)
        sum = checksum(sum, screens[scr_shown_screen(state)]);
    }
    end = write_hex(end, track, 1, ' ');
    end = write_hex(end, sum, 8, ' ');
    end = write_hex(end, now() - start, 4, '\n');
  }
  save(text, end - text);
  return 0;
}
