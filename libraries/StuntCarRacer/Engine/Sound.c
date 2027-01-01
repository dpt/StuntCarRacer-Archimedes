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
 * Describe the sounds. The host mixes and plays them.
 *
 * The samples are unsigned bytes. The original makes them signed when it
 * starts.
 */

#include "StuntCarRacer/StuntCarRacer.h"

#include "StuntCarRacer/Engine/Maths.h"
#include "StuntCarRacer/Engine/State.h"

/* ----------------------------------------------------------------------- */

#define PARAMETERS      0xcfca /* sampleParameterTable */
#define PARAMETERS_SIZE 16     /* bytes for each sample */
#define LOAD_ADDRESS    0xe700 /* where the original data was loaded */

#define PITCH_RANGE    0x493e00
#define PITCH_BASE     0x17a
#define LONGEST_PERIOD 0x3ffe
#define LEAST_PERIOD   0x7c

/* ----------------------------------------------------------------------- */

/**
 * Get a big-endian word
 *
 * The data keeps the byte order of the 68000.
 *
 * \param[in] p Its first byte.
 *
 * \return      Value.
 */
static int get_word(const u8 *p)
{
  return p[0] << 8 | p[1];
}

/**
 * Describe a sample
 *
 * Reads the original's table of samples.
 *
 * \param[in]  data   The original program's data.
 * \param[in]  number SCR_SAMPLE_* sound.
 * \param[out] sample What the host needs to play it.
 */
void scr_get_sample(const u8 *data, int number, scr_sample_t *sample)
{
  const u8 *p; /* entry in the table */

  p               = data + PARAMETERS + number * PARAMETERS_SIZE;
  sample->start   = (get_word(p) << 16 | get_word(p + 2)) - LOAD_ADDRESS;
  sample->length  = get_word(p + 6);
  sample->period  = get_word(p + 8);
  sample->volume  = get_word(p + 10);
  sample->channel = get_word(p + 12);
}

/**
 * verticalBlank: Get the period of the engine's sound
 *
 * Conv: The original keeps copies of the sample at a half, a quarter and so on
 *       of its length, and halves the period until one of them suits it. The
 *       pitch is then as if the whole sample played 64 times as fast, which is
 *       what SCR_ENGINE_CLOCK does.
 *
 * \return Ticks of SCR_ENGINE_CLOCK for each byte of the sample.
 */
int scr_engine_period(const scrstate_t *state)
{
  int period; /* ticks for each byte */

  period = PITCH_RANGE / (state->engine_pitch_accumulator + PITCH_BASE);
  if (period > LONGEST_PERIOD)
    period = LONGEST_PERIOD;
  return period < LEAST_PERIOD ? LEAST_PERIOD : period;
}
