/**
 * Data.h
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
 * The game's data file
 */

#ifndef DATA_H
#define DATA_H

#include "StuntCarRacer/StuntCarRacer.h"

/* ----------------------------------------------------------------------- */

/**
 * Load the data file that tools/extract.py makes for the Archimedes.
 *
 * \param[in]  name Name of the file.
 * \param[out] data Place for SCR_FULL_SIZE bytes, each part at its place in the
 *                  original program.
 *
 * \return Non-zero if the whole file was good.
 */
int data_load(const char *name, u8 *data);

#endif /* DATA_H */
