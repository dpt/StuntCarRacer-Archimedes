/**
 * Preview.c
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
 * Compare the track preview with the original's: every track from each side,
 * in both leagues.
 *
 * Usage: test-preview MEMORY.mem
 */

#include "Oracle.h"
#include "Compare.h"
#include "StuntCarRacer/Engine/Maths.h"
#include "StuntCarRacer/Engine/Picture.h"
#include "StuntCarRacer/StuntCarRacer.h"
#include "StuntCarRacer/Engine/Track.h"

static u32 picture[PICTURE_HEIGHT * ROW_WORDS], spread_bits[256];

void scr_play_sample(scrstate_t *from, int number)
{
  (void)from;
  (void)number;
}

static u32 eight_pixels(const u8 *p)
{
  return spread_bits[p[0]] | spread_bits[p[8000]] << 1 |
         spread_bits[p[16000]] << 2 | spread_bits[p[24000]] << 3;
}

static void run(const char *name, int d0, int d1)
{
  m68k_set_reg(M68K_REG_D0, d0);
  m68k_set_reg(M68K_REG_D1, d1);
  call(symbol(name));
}

/* runTrackPreviewScreen without its waits */
static u32 original(u8 *game, int track, int side)
{
  u32 shown;

  shown = be32(game + 0x5be88);
  run("loadPlayerConfiguration", 0, 0);
  game[0x4f024] = 0x40;                  /* displayUpdateFlag */
  game[0x0d457] = side;                  /* cameraAngleIndex */
  game[0x5aab3] = game[0x0e2d0] ? 8 : 9; /* trackColorIndex1 and 2 */
  game[0x5aab2] = game[0x0e2d0] ? 4 : 10;
  run("setBackgroundColor", 15, 0);
  game[0x0d4d3] = 0x80; /* textTransparencyMode */
  m68k_set_reg(M68K_REG_A0, game_base + 0x1d294);
  m68k_set_reg(M68K_REG_A1, be32(game + 0x5be84));
  run("decompressRLEImage", 0, 0);
  memcpy(mem + shown, mem + be32(game + 0x5be84), 0x7d00);
  put32(game_base + 0x5be8c, shown);
  put32(game_base + 0x5be90, shown + 0x284);
  game[0x0d4bc] = 0; /* singleBufferRenderMode */
  run("displayTrackHeader", 0, 0);
  run("setBackgroundColor", 3, 0);
  run("initializeSegmentFlags", 0, 0);
  run("processTrackDataBuffer", 0, track);
  run("initializeLookupTables", 0, 0);
  run("animateDrawBridge", 0, 0);
  run("loadMountainData", 0, 0);
  run("generateTrackSegmentData", 0, 0);
  run("renderTrackPreview", 0, 0);
  run("renderLeagueText", 0, 0x2c);
  return shown;
}

int main(int argc, char **argv)
{
  u8  *game;
  u32  shown;
  long size;
  int  i, k, track, league, side, bad, failed;

  if (argc != 2)
    return 2;
  for (i = 0; i < 256; i++)
    for (k = 0; k < 8; k++)
      if (i & 0x80 >> k)
        spread_bits[i] |= 1u << k * 4;
  failed = 0;
  for (i = 0; i < 8 * 2 * 4; i++)
  {
    track  = i >> 3;
    league = i >> 2 & 1;
    side   = i & 3;
    start("data/StuntCarRacer.slave", "data/game.decrypted");
    memcpy(mem, load(argv[1], &size), MEM_SIZE);
    game = mem + game_base;
    maths_init(game);
    game_data = load("data/game.decrypted", &size);
    load_graphics();
    mem[symbol("animatePaletteToTarget")]     = 0x4e; /* RTS: it waits */
    mem[symbol("animatePaletteToTarget") + 1] = 0x75;
    game[0x0e333]                             = track;
    game[0x0e2d0]                             = league ? 11 : 0;

    state = &games[i & 1];
    init_game(state);
    load_state(game);
    scr_prepare_track(state);
    scr_draw_preview(state, picture, side);

    shown = original(game, track, side);
    bad   = 0;
    for (k = 0; k < PICTURE_HEIGHT * ROW_WORDS; k++)
    {
      if (picture[k] == eight_pixels(mem + shown + k))
        continue;
      if (!bad++)
        printf("track %d league %d side %d: x %d y %d is %08x, want %08x\n",
               track,
               league,
               side,
               k % ROW_WORDS * 8,
               k / ROW_WORDS,
               picture[k],
               eight_pixels(mem + shown + k));
    }
    if (bad)
      printf("%d words differ\n", bad);
    failed += bad != 0;
  }
  printf("preview: %d of %d pictures differ\n", failed, i);
  return failed != 0;
}
