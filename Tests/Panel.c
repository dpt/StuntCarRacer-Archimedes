/**
 * Panel.c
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
 * Compare the damage bar and the instruments with the original's.
 *
 * Usage: test-panel MEMORY.mem...
 *
 * Both start from a race's memory and its two pictures, then draw the same
 * things from the same random state. Both whole pictures must stay the same.
 */

#include "Oracle.h"
#include "Compare.h"
#include "StuntCarRacer/Engine/Display.h"
#include "StuntCarRacer/Engine/Maths.h"
#include "StuntCarRacer/Engine/Panel.h"
#include "StuntCarRacer/Engine/Picture.h"
#include "StuntCarRacer/Engine/Race.h"

#define STEPS    800
#define BUFFER   0x7d00
#define ICON_ROW 190 /* the original draws the icons only in fastRenderBuffer */

static u32 pictures[2][PICTURE_HEIGHT * ROW_WORDS], spread_bits[256], buffers,
    hidden, seed;
static u8 *game;

void scr_play_sample(scrstate_t *from, int number)
{
  (void)from;
  (void)number;
}

static unsigned chance(unsigned limit)
{
  seed = seed * 1664525 + 1013904223;
  return (seed >> 8) % limit;
}

static u32 eight_pixels(const u8 *p)
{
  return spread_bits[p[0]] | spread_bits[p[8000]] << 1 |
         spread_bits[p[16000]] << 2 | spread_bits[p[24000]] << 3;
}

/* What the original's picture n would have at a word, with the icons shown. */
static u32 original(int n, int i)
{
  int x;

  x = i % ROW_WORDS * 8;
  if (i / ROW_WORDS >= ICON_ROW &&
      ((x >= 96 && x < 112) || (x >= 208 && x < 224)))
    return eight_pixels(mem + hidden + i);
  return eight_pixels(mem + buffers + n * BUFFER + i);
}

static int differs(const char *what, int step)
{
  int n, i;

  for (n = 0; n < 2; n++)
    for (i = 0; i < PICTURE_HEIGHT * ROW_WORDS; i++)
    {
      if (pictures[n][i] == original(n, i))
        continue;
      printf("step %d, %s: picture %d x %d y %d is %08x, want %08x\n",
             step,
             what,
             n,
             i % ROW_WORDS * 8,
             i / ROW_WORDS,
             pictures[n][i],
             original(n, i));
      return 1;
    }
  return 0;
}

/* symbol() reads a file each time. */
static u32 address(const char *name)
{
  static struct
  {
    const char *name;
    u32         address;
  } known[20];
  int i;

  for (i = 0; known[i].name; i++)
    if (!strcmp(known[i].name, name))
      return known[i].address;
  known[i].name           = name;
  return known[i].address = symbol(name);
}

static void run(const char *name, int d0, int d1, int d2)
{
  m68k_set_reg(M68K_REG_D0, d0);
  m68k_set_reg(M68K_REG_D1, d1);
  m68k_set_reg(M68K_REG_D2, d2);
  call(address(name));
}

static int decimal(int v)
{
  return v / 10 << 4 | v % 10;
}

static int step(int n)
{
  int i, slot, row, hundredths, level;

  game[0x50476] = chance(2); /* additionalPlayerCount */
  game[0x50479] = chance(12);
  for (i = 0; i < 12; i++)
    game[0x0e336 + i] = chance(11);
  if (n % 16 == 0)
  {
    load_state(game);
    draw_panel(state);
    run("copyMainGameBackground", 0, 0, 0);
    run("setForegroundColor", 14, 0, 0);
    run("setBackgroundColor", 0, 0, 0);
    run("setupDamageBar", 0, 0, 0);
    run("displayHUDText", 0, 0, 0);
    run("renderPlayer1CarGraphic", 0, 0, 11);
    run("renderPlayer2CarGraphic", 0, 0, 11);
    if (differs("panel", n))
      return 1;
    if (state->hole_rendering_position != game[0x0e2cf])
      return puts("holeRenderingPosition"), 1;
  }

  /* Damage: a crack that goes on from the last one, and holes */
  level = game[0x0d455] + chance(12);
  if (level > 255 || n % 16 == 0)
    level = chance(40);
  game[0x0d455] = level;
  for (i = 0; i < 3; i++)
    game[0x0d44f + i] = level + chance(20) > 255 ? 255 : level + chance(20);
  game[0x0d454] = chance(4) ? 0x80 : 0;
  game[0x0d473] = chance(2) ? 0 : chance(32);
  put(game + 0x0d53a, 2, chance(0x2000));
  game[0x0d4a9] = 1 + chance(12);
  game[0x0d46c] = chance(2) ? 0 : chance(256);
  load_state(game);
  update_damage(state);
  run("updateDamageAndTimers", 0, 0, 0);
  if (differs("damage", n))
    return 1;

  game[0x0e320] = decimal(chance(100)); /* boostFuelLevel */
  load_state(game);
  draw_fuel(state);
  run("updateBoostFuelDisplay.boostOk", 0, 0, 0);
  if (differs("fuel", n))
    return 1;

  for (i = 0; i < 24; i++)
  {
    game[0x0e208 + i] = chance(10);
    game[0x0e220 + i] = decimal(chance(60));
    game[0x0e238 + i] = decimal(chance(100));
  }
  slot       = chance(24);
  row        = chance(4);
  hundredths = chance(2) ? 0x80 : 0;
  load_state(game);
  draw_lap_time(state, slot, row, hundredths);
  run("renderLapTimeDisplay", hundredths, row, slot);
  if (differs("lap time", n))
    return 1;

  game[0x0d4ac] = chance(8); /* frameCounter */
  put(game + 0x0d538, 2, chance(4) ? chance(0x8000) : chance(0x10000) % 26000);
  game[0x0d47e] = chance(2) << 7;
  game[0x0d49c] = chance(4) ? 0 : 0x80;
  for (i = 0; i < 2; i++)
  {
    game[0x0d41c + i] = chance(game[0x0e31a]);
    game[0x0d420 + i] = chance(4);
  }
  load_state(game);
  draw_distance(state);
  run("renderDistanceDisplay", 0, 0, 0);
  if (differs("distance", n))
    return 1;

  put(game + 0x0d630, 2, chance(8) ? 0x1000 + chance(0x5a00) : chance(0x10000));
  load_state(game);
  draw_speed(state);
  run("updateSpeedometerBar", 0, 0, 0);
  if (differs("speed", n))
    return 1;
  if (state->previous_speed_bar_length != get(game + 0x0d520, 2, 1))
    return puts("previousSpeedBarLength"), 1;
  return 0;
}

int main(int argc, char **argv)
{
  long size;
  int  f, i, k, n, failed;

  for (i = 0; i < 256; i++)
    for (k = 0; k < 8; k++)
      if (i & 0x80 >> k)
        spread_bits[i] |= 1u << k * 4;
  failed = 0;
  for (f = 1; f < argc; f++)
  {
    start("data/StuntCarRacer.slave", "data/game.decrypted");
    memcpy(mem, load(argv[f], &size), MEM_SIZE);
    game = mem + game_base;
    maths_init(game);
    game_data = load("data/game.decrypted", &size);
    load_graphics();
    buffers          = be32(game + 0x5be84);
    hidden           = symbol("fastRenderBuffer");
    state            = &games[f & 1];
    state->screen[0] = pictures[0];
    state->screen[1] = pictures[1];
    for (n = 0; n < STEPS && !step(n); n++)
    {
    }
    printf(
        "panel: %s: %d steps %s\n", argv[f], n, n == STEPS ? "ok" : "FAILED");
    failed |= n != STEPS;
  }
  return failed || argc < 2;
}
