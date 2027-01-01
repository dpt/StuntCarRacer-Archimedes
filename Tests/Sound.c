/**
 * Sound.c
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
 * Check what the game tells a host about the sounds. We know that the samples
 * follow each other in the data, and the pitch at both ends of its range.
 */

#include <assert.h>
#include <stdio.h>

#include "StuntCarRacer/StuntCarRacer.h"

#include "StuntCarRacer/Engine/State.h"

/* ----------------------------------------------------------------------- */

#define FIRST_SAMPLE 0xdb8

void scr_play_sample(scrstate_t *state, int number)
{
  (void)state;
  (void)number;
}

int main(void)
{
  static u8         data[SCR_DATA_SIZE];
  static scrstate_t state;

  FILE        *file;
  size_t       size;
  int          next;
  int          i;
  scr_sample_t sample;

  file = fopen("data/game.decrypted", "rb");
  assert(file);
  size = fread(data, 1, sizeof(data), file);
  assert(size == sizeof(data));
  fclose(file);

  next = FIRST_SAMPLE;
  for (i = 0; i < SCR_SAMPLES; i++)
  {
    scr_get_sample(data, i, &sample);
    assert(sample.start == next);
    assert(sample.length > 0 && sample.length % 2 == 0);
    assert(sample.period >= 0x7c);
    assert(sample.volume > 0 && sample.volume <= 64);
    assert((sample.channel == 0) == (i == SCR_SAMPLE_ENGINE));
    assert(sample.channel < 4);
    next += sample.length;
  }

  state.engine_pitch_accumulator = 0;
  assert(scr_engine_period(&state) == 12698);
  state.engine_pitch_accumulator = 0x7fff;
  assert(scr_engine_period(&state) == 144);
  puts("sound: good");
  return 0;
}
