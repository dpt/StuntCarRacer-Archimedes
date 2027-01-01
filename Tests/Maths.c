/**
 * Maths.c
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
 * Compare Maths.c with the original routines.
 */

#include "Oracle.h"
#include "StuntCarRacer/Engine/Maths.h"

#define CHECK(what, got, want, a, b)                                           \
  if ((got) != (want))                                                         \
  {                                                                            \
    printf("%s(%d, %d): got %d, want %d\n", what, a, b, got, want);            \
    return 1;                                                                  \
  }

static int pick(random_state_t *r)
{
  static const int edges[8] = {
      0, 1, -1, 32767, -32767, -32768, 0x4000, -0x4000};
  int v;

  v = next_random(r) & 0xff;
  if (v < 16)
    return edges[v & 7];
  v = (s16)((next_random(r) & 0xff) << 8 | (next_random(r) & 0xff));
  return v >> (next_random(r) & 7);
}

int main(void)
{
  u32            f_sine, f_cosine, f_angle, f_size, f_random, seed;
  random_state_t r, s;
  polar_t        p;
  int            i, x, y;

  start("data/StuntCarRacer.slave", "data/game.decrypted");
  maths_init(mem + game_base);
  f_sine   = symbol("calculateSine");
  f_cosine = symbol("calculateCosine");
  f_angle  = symbol("calculateDivision");
  f_size   = symbol("calculateVectorMagnitude");
  f_random = symbol("generateRandomNumber");
  seed     = game_base + 0x53ea2;

  for (i = -32768; i < 32768; i++)
  {
    m68k_set_reg(M68K_REG_D0, i);
    call(f_sine);
    CHECK("sine", sine(i), word(M68K_REG_D0), i, 0);
    m68k_set_reg(M68K_REG_D0, i);
    call(f_cosine);
    CHECK("cosine", cosine(i), word(M68K_REG_D0), i, 0);
  }
  s.high = 0x12345678;
  s.low  = 0x9a;
  put32(seed, s.high);
  mem[seed + 4] = s.low;
  for (i = 0; i < 100000; i++)
  {
    call(f_random);
    x = next_random(&s);
    CHECK("random", x, word(M68K_REG_D0), i, 0);
    CHECK("random state", (int)s.high, (int)be32(mem + seed), i, 0);
  }
  r = s;
  for (i = 0; i < 500000; i++)
  {
    x = pick(&r);
    y = pick(&r);
    /* The original divides by zero, and so traps, for this pair only. */
    if ((x == -32768 && y == 0) || (x == 0 && y == -32768))
      continue;
    m68k_set_reg(M68K_REG_D0, x);
    m68k_set_reg(M68K_REG_D3, y);
    call(f_angle);
    p = angle_of(x, y);
    CHECK("angle", p.angle, word(M68K_REG_D0), x, y);
    CHECK("ratio", (int)p.ratio, (word(M68K_REG_D7) & 0xffff) >> 5, x, y);
    m68k_set_reg(M68K_REG_D4, x);
    m68k_set_reg(M68K_REG_D5, y);
    call(f_size);
    CHECK("magnitude", magnitude(x, y, p.ratio), word(M68K_REG_D0), x, y);
  }
  printf("maths ok\n");
  return 0;
}
