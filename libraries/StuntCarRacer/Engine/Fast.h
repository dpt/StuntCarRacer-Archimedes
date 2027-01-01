/**
 * Fast.h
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
 * The inner loops of the drawing. Fast.c has them in C. A host may leave it out
 * and supply its own: apps/riscos/Fast.s has them in ARM assembler.
 */

#ifndef STUNTCARRACER_FAST_H
#define STUNTCARRACER_FAST_H

#include "C99/Types.h"

/* ----------------------------------------------------------------------- */

#define ALL(colour) ((colour) * 0x11111111u)
#define CLEAR       ALL(1) /* colour 1 is transparent in a graphic */

/* The start of a run: solid words and bytes from the start of the last run. */
#define RUN(words, skip) ((words) << 14 | (skip))
#define RUN_WORDS(run)   ((run) >> 14)
#define RUN_SKIP(run)    ((run) & 0xff)
#define LONGEST_RUN      8

/* ----------------------------------------------------------------------- */

/**
 * Make a mask of the pixels which are not 0
 *
 * \param[in] pixels Pixels, exclusive-ored with CLEAR.
 *
 * \return           All the bits of each of those pixels.
 */
static inline u32 solid(u32 pixels)
{
  u32 mask; /* a bit for each solid pixel */

  mask = pixels | pixels >> 2;
  mask = (mask | mask >> 1) & ALL(1);
  return (mask << 4) - mask;
}

/**
 * Draw eight pixels over others
 *
 * Replaces only where the new pixel is not 0.
 *
 * \param[in,out] to     Word of the screen.
 * \param[in]     pixels Pixels, exclusive-ored with CLEAR.
 */
static inline void overlay(u32 *to, u32 pixels)
{
  if (pixels)
    *to ^= (*to ^ pixels ^ CLEAR) & solid(pixels);
}

/**
 * Fill part of a row.
 *
 * \param[in,out] row    Start of the row.
 * \param[in]     left   First pixel.
 * \param[in]     right  Pixel after the last, not before left.
 * \param[in]     colour Colour, in every pixel.
 */
void fill_span(u32 *row, int left, int right, u32 colour);

/**
 * Fill whole rows of the view, going down the picture.
 *
 * \param[in,out] row    Start of the highest row.
 * \param[in]     rows   Rows, or nothing to fill if not positive.
 * \param[in]     colour Colour, in every pixel.
 */
void fill_block(u32 *row, int rows, u32 colour);

/**
 * Fill rows between two lists of places, going up the picture.
 *
 * Stops early at a row where either list has a negative number, or where the
 * right is before the left.
 *
 * \param[in,out] row    Start of the lowest row.
 * \param[in,out] sides  Places in the left and right lists. They move on past
 *                       the rows that are filled.
 * \param[in]     rows   Most rows to fill.
 * \param[in]     colour Colour, in every pixel.
 * \return Rows filled.
 */
int fill_sides(u32 *row, const int **sides, int rows, u32 colour);

/**
 * Draw a block of a graphic.
 *
 * Both pictures have rows of ROW_WORDS words. Colour 1 is transparent.
 *
 * \param[in,out] to    Place in the screen.
 * \param[in]     from  Place in the graphic.
 * \param[in]     words Words across, at least one.
 * \param[in]     rows  Rows, or nothing to draw if not positive.
 */
void overlay_block(u32 *to, const u32 *from, int words, int rows);

/**
 * Draw the top rows of a graphic from its list of runs.
 *
 * The list leaves out what is transparent, so this is much faster than
 * overlay_block(). Each run starts with RUN(words, skip). After it come that
 * many solid words, or for 0 the solid pixels of one word and the mask of the
 * pixels to keep. The list ends with a run past the last row.
 *
 * \param[in,out] to   Place in the screen.
 * \param[in]     runs List of runs.
 * \param[in]     rows Rows, no more than the graphic has, or nothing to draw if
 *                     not positive.
 */
void overlay_runs(u32 *to, const u32 *runs, int rows);

/**
 * List the pixels of a line that is no steeper than 45 degrees.
 *
 * Lists the pixel to which the line moves at each new row.
 *
 * \param[out] p      Place in the list for the first number.
 * \param[in]  x      First pixel.
 * \param[in]  step   Direction across: 1 or -1.
 * \param[in]  across Columns to go.
 * \param[in]  down   Rows to go, no more than across.
 * \return Place in the list after the last number.
 */
int *line_across(int *p, int x, int step, int across, int down);

/**
 * List the pixels of a line that is steeper than 45 degrees.
 *
 * Lists the pixel of each row but the last.
 *
 * \param[out] p      Place in the list for the first number.
 * \param[in]  x      First pixel.
 * \param[in]  step   Direction across: 1 or -1.
 * \param[in]  across Columns to go.
 * \param[in]  down   Rows to go, more than across.
 * \return Place in the list after the last number.
 */
int *line_down(int *p, int x, int step, int across, int down);

/**
 * Draw an edge upwards along a list of places.
 *
 * Joins the pixels of each row to those of the row below. Stops early at a
 * place that is not inside the view, or is on its left edge.
 *
 * \param[in]     row    Lowest row.
 * \param[in]     p      Place in each row.
 * \param[in,out] x      Place in the row below.
 * \param[in]     rows   Most rows to draw.
 * \param[in]     colour Colour, in every pixel.
 * \return Number of rows drawn.
 */
int draw_steps(u32 *row, const int *p, int *x, int rows, u32 colour);

#endif /* STUNTCARRACER_FAST_H */
