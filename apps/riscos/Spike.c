/**
 * Spike.c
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
 * Step 1 spike: MODE 9, two screen banks, key reading on an ARM2
 *
 * A bar moves across the screen. Z and X steer it, Escape quits. With
 * AUTOTEST it quits after 250 frames. It always saves its measurements as the
 * file "SpikeOut" in the current directory.
 */

#include "swi.h"

#define WIDTH_BYTES 160
#define HEIGHT      256
#define BANK_SIZE   (WIDTH_BYTES * HEIGHT)
#define BAR_WORDS   4

#define KEY_Z      97
#define KEY_X      66
#define KEY_ESCAPE 112

static struct
{
  int magic;       /* "SPIK" */
  int screen_size; /* bytes of screen memory after asking for two banks */
  int bank[2];     /* address of each bank */
  int frames;      /* frames shown */
  int centisecs;   /* time those frames took */
  int fill_cs;     /* time for 50 full-screen C word fills */
  int divide;      /* 1000000 / 7, through our own division */
  int keys;        /* bit set for each key seen: Z, X, Escape */
} report;

static int osbyte(int a, int x, int y)
{
  swi_regs regs = {{0}};

  regs.r[0] = a;
  regs.r[1] = x;
  regs.r[2] = y;
  SWI(OS_Byte, &regs);
  return regs.r[1];
}

static void vdu(int c)
{
  swi_regs regs = {{0}};

  regs.r[0] = c;
  SWI(OS_WriteC, &regs);
}

static int now(void)
{
  swi_regs regs = {{0}};

  SWI(OS_ReadMonotonicTime, &regs);
  return regs.r[0];
}

static int key_down(int key)
{
  return (osbyte(129, key ^ 0xFF, 0xFF) & 0xFF) == 0xFF;
}

static int vdu_variable(int number)
{
  int      block[2];
  int      out[1];
  swi_regs regs = {{0}};

  block[0]  = number;
  block[1]  = -1;
  regs.r[0] = (int)block;
  regs.r[1] = (int)out;
  SWI(OS_ReadVduVariables, &regs);
  return out[0];
}

static int screen_address(void)
{
  return vdu_variable(148); /* address used by the VDU drivers */
}

static int screen_memory(int wanted)
{
  swi_regs regs = {{0}};
  int      have;

  have = vdu_variable(150); /* TotalScreenSize */
  if (have < wanted)
  {
    regs.r[0] = 2; /* screen area */
    regs.r[1] = wanted - have;
    SWI(OS_ChangeDynamicArea, &regs);
  }
  return vdu_variable(150);
}

static void fill(int *p, int words, int value)
{
  while (words >= 8)
  {
    p[0] = p[1] = p[2] = p[3] = p[4] = p[5] = p[6] = p[7]  = value;
    p                                                     += 8;
    words                                                 -= 8;
  }
}

static void draw(int *bank, int x)
{
  int  y;
  int *row;

  fill(bank, BANK_SIZE / 4, 0x11111111);
  for (y = 64; y < 192; y++)
  {
    row    = bank + y * (WIDTH_BYTES / 4) + x;
    row[0] = row[1] = row[2] = row[3] = 0x77777777;
  }
}

int main(void)
{
  int          back;
  int          x;
  int          dx;
  int          start;
  int          i;
  volatile int million;
  volatile int seven;
  swi_regs     regs = {{0}};

  report.magic       = 0x4B495053;
  report.screen_size = screen_memory(2 * BANK_SIZE);

  vdu(22);
  vdu(9);
  for (i = 0; i < 2; i++)
  {
    osbyte(112, i + 1, 0);
    report.bank[i] = screen_address();
  }

  million       = 1000000;
  seven         = 7;
  report.divide = million / seven;

  start = now();
  for (i = 0; i < 50; i++)
    fill((int *)report.bank[1], BANK_SIZE / 4, 0);
  report.fill_cs = now() - start;

  osbyte(229, 1, 0); /* Escape is an ordinary key */
  back  = 1;
  x     = 0;
  dx    = 1;
  start = now();
  for (;;)
  {
    if (key_down(KEY_Z))
    {
      report.keys |= 1;
      dx           = -1;
    }
    if (key_down(KEY_X))
    {
      report.keys |= 2;
      dx           = 1;
    }
    if (key_down(KEY_ESCAPE))
    {
      report.keys |= 4;
      break;
    }

    x += dx;
    if (x < 0)
      x = WIDTH_BYTES / 4 - BAR_WORDS;
    if (x > WIDTH_BYTES / 4 - BAR_WORDS)
      x = 0;

    draw((int *)report.bank[back], x);
    osbyte(113, back + 1, 0); /* show it from the next VSync */
    osbyte(19, 0, 0);
    back ^= 1;
    report.frames++;
#ifdef AUTOTEST
    if (report.frames == 250)
      break;
#endif
  }
  report.centisecs = now() - start;

  osbyte(229, 0, 0);
  osbyte(112, 1, 0);
  osbyte(113, 1, 0);

  regs.r[0] = 10; /* save with file type */
  regs.r[1] = (int)"SpikeOut";
  regs.r[2] = 0xFFD;
  regs.r[4] = (int)&report;
  regs.r[5] = (int)(&report + 1);
  return SWI(OS_File, &regs);
}
