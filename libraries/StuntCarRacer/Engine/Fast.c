/**
 * Fast.c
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
 * The inner loops of the drawing, in C. See Fast.h.
 */

#include "StuntCarRacer/Engine/Picture.h"
#include "StuntCarRacer/Engine/Scene.h"

#include "StuntCarRacer/Engine/Fast.h"

/* ----------------------------------------------------------------------- */

/**
 * Fill part of a row
 *
 * Fills from left up to, but not including, right.
 *
 * \param[in,out] row    Start of the row.
 * \param[in]     left   First pixel.
 * \param[in]     right  Pixel after the last, not before left.
 * \param[in]     colour Colour, in every pixel.
 */
void fill_span(u32 *row, int left, int right, u32 colour)
{
  u32 *p;     /* word */
  u32 *end;   /* word with the right end */
  u32  first; /* mask of the pixels from the left end on */
  u32  last;  /* mask of the pixels before the right end */

  p     = row + (left >> 3);
  end   = row + (right >> 3);
  first = ~0u << (left & 7) * 4;
  last  = (1u << (right & 7) * 4) - 1;
  if (p == end)
  {
    *p ^= (*p ^ colour) & first & last;
    return;
  }
  *p ^= (*p ^ colour) & first;
  while (++p < end)
    *p = colour;
  if (last)
    *p ^= (*p ^ colour) & last;
}

/**
 * Fill whole rows of the view
 *
 * Goes down the picture.
 *
 * \param[in,out] row    Start of the highest row.
 * \param[in]     rows   Rows, or nothing to fill if not positive.
 * \param[in]     colour Colour, in every pixel.
 */
void fill_block(u32 *row, int rows, u32 colour)
{
  int i; /* word in the row */

  for (; rows > 0; rows--, row += ROW_WORDS)
    for (i = 0; i < VIEW_WIDTH / 8; i++)
      row[i] = colour;
}

/**
 * Fill rows between two lists of places
 *
 * Goes up the picture. Stops early at a row where either list has a negative
 * number, or where the right is before the left.
 *
 * \param[in,out] row    Start of the lowest row.
 * \param[in,out] sides  Places in the left and right lists. They move on past
 *                       the rows that are filled.
 * \param[in]     rows   Most rows to fill.
 * \param[in]     colour Colour, in every pixel.
 *
 * \return               Rows filled.
 */
int fill_sides(u32 *row, const int **sides, int rows, u32 colour)
{
  int done; /* rows filled */

  for (done = 0; done < rows; done++, row -= ROW_WORDS)
  {
    if (*sides[0] < 0 || *sides[1] < *sides[0])
      break;
    fill_span(row, *sides[0]++, *sides[1]++, colour);
  }
  return done;
}

/**
 * Draw a block of a graphic
 *
 * Colour 1 is transparent.
 *
 * \param[in,out] to    Place in the screen.
 * \param[in]     from  Place in the graphic.
 * \param[in]     words Words across, at least one.
 * \param[in]     rows  Rows, or nothing to draw if not positive.
 */
void overlay_block(u32 *to, const u32 *from, int words, int rows)
{
  int i; /* word in the row */

  for (; rows > 0; rows--, to += ROW_WORDS, from += ROW_WORDS)
    for (i = 0; i < words; i++)
      overlay(to + i, from[i] ^ CLEAR);
}

/**
 * Draw the top rows of a graphic from its list of runs
 *
 * Fast.h describes the list.
 *
 * \param[in,out] to   Place in the screen.
 * \param[in]     runs List of runs.
 * \param[in]     rows Rows, no more than the graphic has, or nothing to draw if
 *                     not positive.
 */
void overlay_runs(u32 *to, const u32 *runs, int rows)
{
  const u32 *end; /* word after the last row */
  int        i;   /* word in the run */
  int        n;   /* solid words */

  end = to + rows * ROW_WORDS;
  for (;;)
  {
    to += RUN_SKIP(*runs) / 4;
    if (to >= end)
      return;
    n = RUN_WORDS(*runs++);
    if (n == 0)
    {
      *to   = (*to & runs[1]) | runs[0];
      runs += 2;
    }
    for (i = 0; i < n; i++)
      to[i] = *runs++;
  }
}

/**
 * List the pixels of a line that is no steeper than 45 degrees
 *
 * Lists the pixel to which the line moves at each new row.
 *
 * \param[out] p      Place in the list for the first number.
 * \param[in]  x      First pixel.
 * \param[in]  step   Direction across: 1 or -1.
 * \param[in]  across Columns to go.
 * \param[in]  down   Rows to go, no more than across.
 *
 * \return            Place in the list after the last number.
 */
int *line_across(int *p, int x, int step, int across, int down)
{
  int n;     /* columns left */
  int error; /* error of the line, for the next step */

  error = -1 - (across >> 1);
  for (n = across; n > 0; n--)
  {
    x     += step;
    error += down;
    if (error >= 0)
    {
      error -= across;
      *p++   = x;
    }
  }
  return p;
}

/**
 * List the pixels of a line that is steeper than 45 degrees
 *
 * Lists the pixel of each row but the last.
 *
 * \param[out] p      Place in the list for the first number.
 * \param[in]  x      First pixel.
 * \param[in]  step   Direction across: 1 or -1.
 * \param[in]  across Columns to go.
 * \param[in]  down   Rows to go, more than across.
 *
 * \return            Place in the list after the last number.
 */
int *line_down(int *p, int x, int step, int across, int down)
{
  int n;     /* rows left */
  int error; /* error of the line, for the next step */

  error = -1 - (down >> 1);
  for (n = down; n > 0; n--)
  {
    *p++   = x;
    error += across;
    if (error >= 0)
    {
      error -= down;
      x     += step;
    }
  }
  return p;
}

/**
 * Draw an edge upwards along a list of places
 *
 * Joins the pixels of each row to those of the row below. Stops early at a
 * place that is not inside the view, or is on its left edge.
 *
 * \param[in]     row    Lowest row.
 * \param[in]     p      Place in each row.
 * \param[in,out] x      Place in the row below.
 * \param[in]     rows   Most rows to draw.
 * \param[in]     colour Colour, in every pixel.
 *
 * \return               Number of rows drawn.
 */
int draw_steps(u32 *row, const int *p, int *x, int rows, u32 colour)
{
  int n;    /* rows drawn */
  int next; /* place in this row */

  for (n = 0; n < rows; n++, row -= ROW_WORDS)
  {
    next = p[n];
    if (next <= 0 || next >= VIEW_WIDTH)
      break;
    if (*x < next)
      fill_span(row, *x + 1, next + 1, colour);
    else if (*x > next)
      fill_span(row, next, *x, colour);
    else
      fill_span(row, next, next + 1, colour);
    *x = next;
  }
  return n;
}
