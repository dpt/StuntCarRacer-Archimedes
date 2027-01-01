/**
 * Paint.h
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

#ifndef STUNTCARRACER_PAINT_H
#define STUNTCARRACER_PAINT_H

#include "C99/Types.h"

#include "StuntCarRacer/Engine/State.h"

/* ----------------------------------------------------------------------- */

/**
 * Draw the view from the car.
 *
 * Draws the horizon, mountains, road and opponent. Call it after build_scene.
 *
 * \param[in,out] state Game state.
 * \param[out] view     Top left of the view, in a picture.
 */
void paint_scene(scrstate_t *state, u32 *view);

/**
 * Draw a segment of the track preview.
 *
 * Call it after build_preview_segment.
 *
 * \param[in,out] state Game state.
 * \param[out] view     Top left of the view, in a picture.
 */
void paint_preview_segment(scrstate_t *state, u32 *view);

#endif /* STUNTCARRACER_PAINT_H */
