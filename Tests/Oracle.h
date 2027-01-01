/**
 * Oracle.h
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
 * Call original 68000 routines from a test. Include this once per test.
 * Labels come from build/symbols.txt.
 */

#define REF_LIBRARY
#include "C99/Types.h"

#include "../ref/ref.c"

#define RETURN_TO 0x1010

static u32 symbol(const char *want)
{
  char     name[200];
  unsigned hunk, offset;
  FILE    *f;

  f = fopen("build/symbols.txt", "r");
  if (f == NULL)
    die("no build/symbols.txt");
  while (fscanf(f, "%u %x %199s", &hunk, &offset, name) == 3)
    if (!strcmp(name, want))
    {
      fclose(f);
      return hunk_base[hunk] + offset;
    }
  die(want);
  return 0;
}

/* Run a routine until it returns, with interrupts off. */
static void call(u32 address)
{
  u32 sp;
  int limit;

  put32(RETURN_TO, 0x60fe60fe); /* bra to itself */
  sp = MEM_SIZE - 0x100;
  put32(sp, RETURN_TO);
  m68k_set_reg(M68K_REG_SR, 0x2700);
  m68k_set_reg(M68K_REG_SP, sp);
  m68k_set_reg(M68K_REG_PC, address);
  /* Running on past the return only repeats the branch, so take many
   * instructions at once. */
  for (limit = 200000; m68k_get_reg(NULL, M68K_REG_PC) != RETURN_TO; limit--)
  {
    if (limit == 0)
      die("routine did not return");
    m68k_execute(SLICE);
  }
}

static int word(int reg)
{
  return (s16)m68k_get_reg(NULL, reg);
}
