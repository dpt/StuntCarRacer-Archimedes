/**
 * Compare.h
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
 * Copy the simulation's state to and from the original's memory.
 */

#include "StuntCarRacer/Engine/State.h"

/* The game that the tests use now; there are two, which take turns. */
static scrstate_t games[2], *state = games;

static const struct
{
  const char *name;
  u32         offset, bytes;
} fields[] = {
#define SIZE_B                           1
#define SIZE_W                           2
#define SIZE_U                           2
#define SIZE_L                           4
#define FIELD(kind, name, offset, count) {#name, offset, (count) * SIZE_##kind},
    STATE(FIELD)};

static int get(const u8 *p, int size, int is_signed)
{
  if (size == 1)
    return p[0];
  if (size == 4)
    return (int)be32(p);
  return is_signed ? (s16)(p[0] << 8 | p[1]) : p[0] << 8 | p[1];
}

static void put(u8 *p, int size, int v)
{
  for (; size > 0; size--)
    *p++ = v >> 8 * (size - 1);
}

static void load_state(const u8 *data)
{
  int i;

#define LOAD(kind, name, offset, count)                                        \
  for (i = 0; i < count; i++)                                                  \
    ((int *)&state->name)[i] =                                                 \
        get(data + offset + i * SIZE_##kind, SIZE_##kind, *#kind == 'W');
  STATE(LOAD)
  state->random.high = be32(data + 0x53ea2);
  state->random.low  = data[0x53ea6];
  memcpy(
      state->drawbridge, data + DRAWBRIDGE_HEIGHTS, sizeof(state->drawbridge));
}

static void store_state(u8 *data)
{
  int i;

#define STORE(kind, name, offset, count)                                       \
  for (i = 0; i < count; i++)                                                  \
    put(data + offset + i * SIZE_##kind, SIZE_##kind, ((int *)&state->name)[i]);
  STATE(STORE)
  put(data + 0x53ea2, 4, state->random.high);
  data[0x53ea6] = state->random.low;
  memcpy(
      data + DRAWBRIDGE_HEIGHTS, state->drawbridge, sizeof(state->drawbridge));
}

/* A variable that its type in the original could not hold, or NULL. */
static const char *out_of_range(void)
{
  u8  bytes[4];
  int i, v;

#define CHECK(kind, name, offset, count)                                       \
  for (i = 0; i < count; i++)                                                  \
  {                                                                            \
    v = ((int *)&state->name)[i];                                              \
    put(bytes, SIZE_##kind, v);                                                \
    if (get(bytes, SIZE_##kind, *#kind == 'W') != v)                           \
      return #name;                                                            \
  }
  STATE(CHECK)
  return NULL;
}

/* Compare two copies of the game's memory; returns 1 if they differ. */
static int report(const u8 *got, const u8 *want, int call, int show)
{
  const char *name;
  u32         a, i;

  if (!memcmp(got, want, GAME_SIZE))
    return 0;
  for (a = 0; a < GAME_SIZE && show; a++)
  {
    if (got[a] == want[a])
      continue;
    name = "not in STATE";
    for (i = 0; i < sizeof(fields) / sizeof(*fields); i++)
      if (a - fields[i].offset < fields[i].bytes)
        name = fields[i].name;
    printf("call %d: %05x %s: got %02x, want %02x\n",
           call,
           a,
           name,
           got[a],
           want[a]);
  }
  return 1;
}
