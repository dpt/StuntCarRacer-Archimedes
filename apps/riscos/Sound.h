/**
 * Sound.h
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
 * Sound for the Archimedes
 */

#ifndef SOUND_H
#define SOUND_H

#include "StuntCarRacer/StuntCarRacer.h"

/* ----------------------------------------------------------------------- */

/**
 * Take over the sound system. Call sound_finish() before leaving the program.
 *
 * \param[in,out] data The game's data, whose samples change to VIDC's format.
 */
void sound_start(u8 *data);

/**
 * Give back the sound system.
 */
void sound_finish(void);

/**
 * Play a sample from its start.
 *
 * \param[in] number SCR_SAMPLE_* sound.
 */
void sound_play(int number);

/**
 * Stop all sounds.
 */
void sound_silence(void);

/**
 * Change the pitch of the engine.
 *
 * \param[in] period Period, as from scr_engine_period().
 */
void sound_set_engine(int period);

#endif /* SOUND_H */
