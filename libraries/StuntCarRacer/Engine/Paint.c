/**
 * Paint.c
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
 * Fills the shapes between the lines that Scene.c made. Rows are filled from
 * the bottom of a shape to its top.
 */

#include "StuntCarRacer/Engine/Maths.h"
#include "StuntCarRacer/Engine/Paint.h"
#include "StuntCarRacer/Engine/Fast.h"
#include "StuntCarRacer/Engine/Picture.h"
#include "StuntCarRacer/Engine/Scene.h"
#include "StuntCarRacer/Engine/State.h"

/* ----------------------------------------------------------------------- */

#define OUTCODES 0x0f000000u

#define SKY    7
#define GROUND 13
#define BLACK  0
#define SIDE   15

/* ----------------------------------------------------------------------- */

/**
 * Choose the colour to fill with
 *
 * Repeats the colour in every pixel of a word.
 *
 * \param[in] colour Colour, 0 to 15.
 */
static void set_colour(scrstate_t *state, int colour)
{
  state->paint.colour = colour * 0x11111111u;
}

/**
 * Fill whole rows
 *
 * Fills the full width of the view.
 *
 * \param[in] from First row.
 * \param[in] to   Row after the last.
 */
static void fill_rows(scrstate_t *state, int from, int to)
{
  for (; from < to; from++)
    fill_span(state->paint.view + from * ROW_WORDS,
              0,
              VIEW_WIDTH,
              state->paint.colour);
}

/* ----------------------------------------------------------------------- */

/**
 * scanlinePolygonFill: Fill between two lines
 *
 * The lines start on the same row. When one ends, the next on its side takes
 * over, while any are spare.
 *
 * \param[in] left       Line on the left.
 * \param[in] next_left  Line to follow it.
 * \param[in] next_right Line to follow the one on the right.
 * \param[in] right      Line on the right.
 * \param[in] spare      Number of lines that may follow.
 */
static void fill_between(scrstate_t *state,
                         const int  *left,
                         const int  *next_left,
                         const int  *next_right,
                         const int  *right,
                         int         spare)
{
  int        y;        /* row, counted from 1 */
  const int *sides[2]; /* next x on the left and right sides */
  u32       *row;      /* start of the row */
  int        done;     /* rows filled */
  int        x1;       /* left end */
  int        x2;       /* right end */

  y = *left;
  if (*right != y || y <= 0)
    return;
  sides[0] = left + 4;
  sides[1] = right + 4;
  row      = state->paint.view + (y - 1) * ROW_WORDS;
  for (; y > 0; y--, row -= ROW_WORDS)
  {
    done  = fill_sides(row, sides, y, state->paint.colour);
    y    -= done;
    row  -= done * ROW_WORDS;
    if (y <= 0)
      return;
    while ((x1 = *sides[0]++) < 0)
    {
      if (--spare < 0)
        return;
      left      = next_left;
      next_left = next_right;
      if (*left != y)
        return;
      sides[0] = left + 4;
    }
    while ((x2 = *sides[1]++) < 0)
    {
      if (--spare < 0)
        return;
      right      = next_right;
      next_right = next_left;
      if (*right != y)
        return;
      sides[1] = right + 4;
    }
    if (x2 > x1)
      fill_span(row, x1, x2, state->paint.colour);
    else if (x2 < x1 && state->paint.is_car)
      return;
  }
}

/**
 * sortTriangleVertices: Fill a triangle
 *
 * Finds the two sides that start at the bottom.
 *
 * \param[in] a First side.
 * \param[in] b Second side.
 * \param[in] c Third side.
 */
static void fill_triangle(scrstate_t *state,
                          const int  *a,
                          const int  *b,
                          const int  *c)
{
  if (*a == *c)
    fill_between(state, a, b, b, c, 1);
  else if (*a == *b)
    fill_between(state, b, c, c, a, 1);
  else
    fill_between(state, c, a, a, b, 1);
}

/**
 * renderQuadrilateral: Fill a quadrilateral
 *
 * Finds the two sides that start at the bottom.
 *
 * \param[in] a First side.
 * \param[in] b Second side.
 * \param[in] c Third side.
 * \param[in] d Fourth side.
 */
static void fill_quad(
    scrstate_t *state, const int *a, const int *b, const int *c, const int *d)
{
  if (*a == *d ? *c == *b && *a < *c : *c == *b)
    fill_between(state, c, d, a, b, 2);
  else if (*a > *d)
    fill_between(state, b, c, d, a, 2);
  else if (*a < *d)
    fill_between(state, d, a, b, c, 2);
  else
    fill_between(state, a, b, c, d, 2);
}

/**
 * Fill a quadrilateral if it can be seen
 *
 * Does nothing if a side is missing or it is all outside the view.
 *
 * \param[in] a      First side.
 * \param[in] b      Second side.
 * \param[in] c      Third side.
 * \param[in] d      Fourth side.
 * \param[in] colour Colour.
 */
static void quad(scrstate_t *state, u32 a, u32 b, u32 c, u32 d, int colour)
{
  if (a == NO_LINE || b == NO_LINE || c == NO_LINE || d == NO_LINE)
    return;
  if (a & b & c & d & OUTCODES)
    return;
  set_colour(state, colour);
  fill_quad(state,
            LINE_AT(state, a),
            LINE_AT(state, b),
            LINE_AT(state, c),
            LINE_AT(state, d));
}

/* ----------------------------------------------------------------------- */

/*
 * The sides form a ring. It begins at RING_BASE; further sides are added at
 * both ends, so that ring_start is before RING_BASE and ring_end after it.
 */
#define RING_BASE 64

/**
 * initializeEdgeSortBuffers: Find the bottoms of a shape
 *
 * Goes once round the ring and lists each place where the sides stop falling
 * and start to rise. This is the first part of the original routine.
 *
 * \param[in] first_flag Flags of the side at RING_BASE.
 */
static void find_bottoms(scrstate_t *state, int first_flag)
{
  int        rising; /* whether the last side went up */
  const int *line;   /* side */
  int        next;   /* place of the next side in the ring */
  int        low;    /* lower y of the last side */
  int        high;   /* upper y of the last side */
  int        i;      /* place of the side in the ring */
  int        turned; /* whether the direction changed */

  state->paint.bottom_count = 0;
  rising                    = !(first_flag & LINE_SWAPPED);
  line                      = LINE_AT(state, state->paint.ring[RING_BASE]);
  next                      = RING_BASE + 1;
  do
  {
    low  = line[0];
    high = line[1];
    if (next == state->paint.ring_end)
      next = state->paint.ring_start;
    i    = next++;
    line = LINE_AT(state, state->paint.ring[i]);
    if (line[0] == line[1])
    {
      turned = i == RING_BASE && first_flag & LINE_SWAPPED && rising;
    }
    else if (line[0] == high)
    {
      turned = rising;
    }
    else if (line[1] == low)
    {
      rising = 1;
      turned = 0;
    }
    else
    {
      turned = 1;
    }
    if (!turned)
      continue;
    rising = !rising;
    if (rising)
      continue;
    state->paint.bottoms[state->paint.bottom_count].y    = line[0];
    state->paint.bottoms[state->paint.bottom_count].left = i;
    state->paint.bottoms[state->paint.bottom_count++].right =
        (i == state->paint.ring_start ? state->paint.ring_end : i) - 1;
  } while (i != RING_BASE);
}

/**
 * Test whether a side is in part of the ring
 *
 * The part runs from left round to right, and may pass the end of the ring.
 *
 * \param[in] side  Place of the side.
 * \param[in] left  First place.
 * \param[in] right Last place.
 *
 * \return          Non-zero if the side is in that part.
 */
static int is_between(int side, int left, int right)
{
  if (left > right)
    return side > left || side <= right;
  return side >= left && side <= right;
}

/**
 * findActiveEdgesForScanline: Take the lowest unused bottom
 *
 * Looks between two sides. Another bottom there is where the shape divides in
 * two.
 *
 * \param[in] left  Place of the left side.
 * \param[in] right Place of the right side.
 *
 * \return          Bottom, whose y is negative if there is none.
 */
static bottom_t next_bottom(scrstate_t *state, int left, int right)
{
  static const bottom_t none = {-1, 0, 0};
  int                   found;  /* lowest bottom so far, or -1 */
  int                   i;      /* bottom */
  bottom_t              result; /* bottom to return */

  found = -1;
  for (i = state->paint.bottom_count - 1; i >= 0; i--)
  {
    if (state->paint.bottoms[i].y < 0 ||
        (found >= 0 &&
         state->paint.bottoms[found].y >= state->paint.bottoms[i].y))
      continue;
    if (is_between(state->paint.bottoms[i].right, left, right))
      found = i;
  }
  if (found < 0)
    return none;
  result                        = state->paint.bottoms[found];
  state->paint.bottoms[found].y = -1;
  return result;
}

/**
 * initializeEdgeSortBuffers: Fill the shape in the ring
 *
 * Fills from the lowest bottom up. Where the shape divides, fills the left
 * part first while the right one waits. This is the rest of the original
 * routine.
 *
 * \param[in] first_flag Flags of the side at RING_BASE.
 */
static void fill_ring(scrstate_t *state, int first_flag)
{
  bottom_t   now;      /* sides being followed */
  const int *sides[2]; /* next x on the left and right sides */
  int        done;     /* rows filled */
  int        y;        /* row, counted from 1 */
  bottom_t   split;    /* place where the shape divides next */
  int        depth;    /* number of parts that wait */
  u32       *row;      /* start of the row */
  int        x1;       /* left end */
  int        x2;       /* right end */

  find_bottoms(state, first_flag);
  now = next_bottom(state, state->paint.ring_start, state->paint.ring_end - 1);
  if (now.y < 0)
    return;
  sides[0] = LINE_AT(state, state->paint.ring[now.left]);
  sides[1] = LINE_AT(state, state->paint.ring[now.right]);
  y        = *sides[0];
  if (*sides[1] != y || y < 1 || y > VIEW_HEIGHT)
    return;
  sides[0] += 4;
  sides[1] += 4;
  split     = next_bottom(state, now.left, now.right);
  depth     = 0;
  for (;;)
  {
    while (y == split.y)
    { /* go on with the left part; the right one waits */
      state->paint.waiting[depth].y         = y;
      state->paint.waiting[depth].left      = split.left;
      state->paint.waiting[depth].right     = now.right;
      state->paint.waiting[depth++].right_x = sides[1];
      now.right                             = split.right;
      sides[1] = LINE_AT(state, state->paint.ring[now.right]) + 4;
      split    = next_bottom(state, now.left, now.right);
    }
    row = state->paint.view + (y - 1) * ROW_WORDS;
    for (; y > 0 && y != split.y; y--, row -= ROW_WORDS)
    {
      done  = fill_sides(row,
                         sides,
                         split.y > 0 && split.y < y ? y - split.y : y,
                         state->paint.colour);
      y    -= done;
      row  -= done * ROW_WORDS;
      if (y <= 0 || y == split.y)
        break;
      while ((x1 = *sides[0]++) < 0)
      {
        if (++now.left == state->paint.ring_end)
          now.left = state->paint.ring_start;
        if (now.left == now.right)
          goto part_done;
        sides[0] = LINE_AT(state, state->paint.ring[now.left]);
        if (*sides[0] != y)
          return;
        sides[0] += 4;
      }
      while ((x2 = *sides[1]++) < 0)
      {
        if (now.right == state->paint.ring_start)
          now.right = state->paint.ring_end;
        if (--now.right == now.left)
          goto part_done;
        sides[1] = LINE_AT(state, state->paint.ring[now.right]);
        if (*sides[1] != y)
          return;
        sides[1] += 4;
      }
      if (x2 > x1)
        fill_span(row, x1, x2, state->paint.colour);
    }
    if (y > 0)
      continue;
  part_done:
    if (--depth < 0)
      return;
    y         = state->paint.waiting[depth].y;
    now.left  = state->paint.waiting[depth].left;
    now.right = state->paint.waiting[depth].right;
    sides[1]  = state->paint.waiting[depth].right_x;
    sides[0]  = LINE_AT(state, state->paint.ring[now.left]) + 4;
    split     = next_bottom(state, now.left, now.right);
  }
}

/* ----------------------------------------------------------------------- */

/**
 * calculateEdgeIntersection: Measure the way round the view
 *
 * Measures clockwise from the top left corner.
 *
 * \param[in] x X of a point on the edge of the view.
 * \param[in] y Y of the point.
 *
 * \return      Distance round the edge.
 */
static int around(int x, int y)
{
  if (y == 0)
    return x;
  if (x == VIEW_WIDTH)
    return 0x100 + y;
  if (y == VIEW_HEIGHT)
    return 0x280 - x;
  return 0x300 - y;
}

/**
 * clipLineAndMakeEdge: Add a side along the edge of the view
 *
 * Makes an upright line and adds it to the ring.
 *
 * \param[in] x        X of the line.
 * \param[in] from     Y of its first end.
 * \param[in] to       Y of its second end.
 * \param[in] at_start Non-zero to add it to the start of the ring.
 *
 * \return             Zero if there is no room, or an end is outside the view.
 */
static int add_side(scrstate_t *state, int x, int from, int to, int at_start)
{
  int *p; /* place in the line buffer */
  int  n; /* length of the line, then rows left */

  if (state->line_end > LINE_WORDS || (unsigned)from > VIEW_HEIGHT ||
      (unsigned)to > VIEW_HEIGHT)
    return 0;
  if (at_start)
    state->paint.ring[--state->paint.ring_start] = state->line_end;
  else
    state->paint.ring[state->paint.ring_end++] = state->line_end;
  p    = state->line_buffer + state->line_end;
  n    = from - to;
  *p++ = n < 0 ? to : from;
  *p++ = n < 0 ? from : to;
  *p++ = x;
  *p++ = x;
  for (n = absolute(n); n > 0; n--)
    *p++ = x;
  *p++            = LINE_END;
  state->line_end = p - state->line_buffer;
  return 1;
}

/**
 * Follow the edge of the view between two points
 *
 * Goes clockwise from the first point to the second and adds the sides on the
 * way. Lines along the top and bottom are not needed.
 *
 * \param[in] x1       X of the first point.
 * \param[in] y1       Y of the first point.
 * \param[in] x2       X of the second point.
 * \param[in] y2       Y of the second point.
 * \param[in] at_start Non-zero to add the sides to the start of the ring.
 *
 * \return             Zero if the points cannot be joined.
 */
static int follow_edge(
    scrstate_t *state, int x1, int y1, int x2, int y2, int at_start)
{
  int turn;  /* times round the view */
  int place; /* x along the top or bottom, savedXCoordinate */

  turn  = 0;
  place = x1; /* savedXCoordinate */
  if (x1 != VIEW_WIDTH)
  {
    if (x1 == 0)
      goto left_side;
    if (y1 == VIEW_HEIGHT)
      goto bottom_side;
    if (y1 == 0)
      goto top_side;
    return 0;
  }
  for (; turn < 3; turn++)
  {
    if (x2 == VIEW_WIDTH && y1 <= y2)
      return add_side(state, VIEW_WIDTH, y1, y2, at_start);
    if (!add_side(state, VIEW_WIDTH, y1, VIEW_HEIGHT, at_start))
      return 0;
    y1 = VIEW_HEIGHT;
  bottom_side:
    if (y2 == VIEW_HEIGHT && place >= x2)
      return 1;
    place = 0;
  left_side:
    if (x2 == 0 && y1 >= y2)
      return add_side(state, 0, y1, y2, at_start);
    if (!add_side(state, 0, y1, 0, at_start))
      return 0;
    y1 = 0;
  top_side:
    if (y2 == 0 && place <= x2)
      return 1;
    place = VIEW_WIDTH;
  }
  return 0;
}

enum
{
  SURFACE,
  LEFT_SIDE,
  RIGHT_SIDE
}; /* renderingFlag */

/**
 * checkEdgeClippingRequired: Join the ends of the ring
 *
 * The shorter way round the view is right, except from some places beside the
 * road.
 *
 * \param[in] x1   X of the last point.
 * \param[in] y1   Y of the last point.
 * \param[in] x2   X of the first point.
 * \param[in] y2   Y of the first point.
 * \param[in] kind Part of the road: SURFACE, LEFT_SIDE or RIGHT_SIDE.
 *
 * \return         Zero if the ends cannot be joined.
 */
static int close_ring(
    scrstate_t *state, int x1, int y1, int x2, int y2, int kind)
{
  int distance; /* way round, then distance from the middle of the road */
  int swap;     /* whether to go round the other way */
  int side;     /* flags for a car on the outer side */

  distance = around(x2, y2) - around(x1, y1);
  swap     = distance < 0 ? distance > -0x180 : distance >= 0x180;
  if (swap && kind == SURFACE)
  {
    swap = state->off_road_side_flags != 0;
  }
  else if (swap)
  {
    distance = absolute(state->offset_from_road_center);
    side     = kind == LEFT_SIDE ? 2 : 0x80;
    if (state->off_road_side_flags == side && distance >= 0xc5 &&
        distance < 0x240)
    {
      if (kind == LEFT_SIDE)
        swap = (y2 != 0 && (x2 != 0 || y2 >= 0x40)) || y1 <= y2;
      else
        swap = (y1 != 0 && (x1 != VIEW_WIDTH || y1 >= 0x40)) || y2 <= y1;
    }
  }
  return swap ? follow_edge(state, x2, y2, x1, y1, 1)
              : follow_edge(state, x1, y1, x2, y2, 0);
}

/* ----------------------------------------------------------------------- */

/**
 * Choose the colour of the side of the road
 *
 * Alternate segments differ.
 *
 * \param[in] s Section.
 *
 * \return      Colour.
 */
static int side_colour(scrstate_t *state, int s)
{
  return state->paint.is_plain            ? state->paint.trim
         : state->sections[s].segment & 1 ? state->paint.side
                                          : SIDE;
}

/**
 * extractVertexCoordinates: Find the x of the end of a line
 *
 * This is its start if it was swapped.
 *
 * \param[in] line Line.
 * \param[in] flag Flags of the line.
 *
 * \return         X of the end.
 */
static int end_x(scrstate_t *state, u32 line, int flag)
{
  return LINE_AT(state, line)[flag & LINE_SWAPPED ? 2 : 3];
}
/**
 * extractVertexCoordinates: Find the y of the end of a line
 *
 * This is its start if it was swapped.
 *
 * \param[in] line Line.
 * \param[in] flag Flags of the line.
 *
 * \return         Y of the end.
 */
static int end_y(scrstate_t *state, u32 line, int flag)
{
  return LINE_AT(state, line)[flag & LINE_SWAPPED ? 0 : 1];
}

/**
 * Fill part of the road or of one of its sides
 *
 * Fills between the sections from start to current. Lines called ahead go
 * forwards round the ring from the one across the road at start, and lines
 * called back go backwards.
 *
 * \param[in] start  First section, which is the farthest.
 * \param[in] across Which line of a section goes across.
 * \param[in] ahead  Which line goes forwards round the ring.
 * \param[in] back   Which line goes backwards round the ring.
 * \param[in] kind   Part of the road: SURFACE, LEFT_SIDE or RIGHT_SIDE.
 */
static void fill_road(
    scrstate_t *state, int start, int across, int ahead, int back, int kind)
{
  int s;          /* section */
  u32 line;       /* line */
  u32 common;     /* outcodes that all the lines share */
  int first_flag; /* flags of the first line */
  int back_flag;  /* flags of the last line that goes back */
  int ahead_flag; /* flags of the last line that goes ahead */

  s    = start;
  line = common = state->sections[s].line[across];
  first_flag = back_flag       = line >> 24;
  ahead_flag                   = first_flag ^ LINE_SWAPPED;
  state->paint.ring_start      = RING_BASE;
  state->paint.ring_end        = RING_BASE + 1;
  state->paint.ring[RING_BASE] = line;
  while (s != 1)
  {
    common &= line = state->sections[s].line[ahead];
    if (line != NO_LINE)
    {
      common &= state->sections[s].line[back];
      if (state->sections[s].line[back] == NO_LINE)
        line = NO_LINE;
    }
    if (line == NO_LINE)
    {
      if (s == state->paint.section)
        return;
      break;
    }
    ahead_flag                                 = line >> 24;
    state->paint.ring[state->paint.ring_end++] = line;
    line                                       = state->sections[s].line[back];
    back_flag                                  = line >> 24;
    state->paint.ring[--state->paint.ring_start] = line;
    if (--s == state->paint.current)
      break;
  }
  if (s != 1 || (s == state->paint.current && start != 1))
  {
    common &= line = state->sections[s].line[across];
    if (line == NO_LINE)
      return;
    state->paint.ring[state->paint.ring_end++] = line;
  }
  else
  { /* the nearest: close it at the edge of the view */
    common &= line = state->sections[1].line[ahead];
    if (line != NO_LINE)
    {
      ahead_flag                                 = line >> 24;
      state->paint.ring[state->paint.ring_end++] = line;
    }
    line    = state->paint.ring[state->paint.ring_end - 1];
    common &= state->sections[1].line[back];
    if (state->sections[1].line[back] != NO_LINE)
    {
      back_flag = state->sections[1].line[back] >> 24;
      state->paint.ring[--state->paint.ring_start] =
          state->sections[1].line[back];
    }
    if (!close_ring(
            state,
            end_x(state, line, ahead_flag),
            end_y(state, line, ahead_flag),
            end_x(state, state->paint.ring[state->paint.ring_start], back_flag),
            end_y(state, state->paint.ring[state->paint.ring_start], back_flag),
            kind))
      return;
  }
  if (!(common & OUTCODES))
    fill_ring(state, first_flag);
}

#define NO_MORE -2

/**
 * Find where a line ends on the next row
 *
 * After the places in the list comes the end of the line.
 *
 * \param[in,out] p       Place in the list.
 * \param[in]     last    X of the end of the line.
 * \param[in,out] is_last Non-zero once the end has been used.
 *
 * \return                X, or NO_MORE after the end.
 */
static int next_x(const int **p, int last, int *is_last)
{
  int x; /* place from the list */

  x = *(*p)++;
  if (x < 0)
  {
    if (*is_last)
      return NO_MORE;
    *is_last = 1;
    (*p)--;
    x = last;
  }
  return x ? x : -1; /* so that a line to the left edge goes on */
}

/**
 * rasterizeVerticalEdge: Draw a line one pixel wide
 *
 * Leaves out the rows where the line runs along the edge of the view.
 *
 * \param[in] line   Line.
 * \param[in] colour Colour.
 */
static void draw_edge(scrstate_t *state, u32 line, int colour)
{
  const int *p;       /* next x in the list */
  int        y;       /* row */
  int        x;       /* pixel */
  int        last;    /* x of the end of the line */
  int        step;    /* direction across the row */
  int        limit;   /* edge of the view */
  u32       *row;     /* start of the row */
  int        done;    /* rows drawn so far */
  int        is_last; /* whether the end of the line has been used */
  int        next;    /* last pixel of this row */
  int        is_out;  /* whether the line leaves the view in this row */
  int        end;     /* last pixel in the view */

  if (line == NO_LINE)
    return;
  p = LINE_AT(state, line);
  if (p[1] >= VIEW_HEIGHT)
    return;
  y     = p[0] - 1;
  x     = p[2];
  last  = p[3];
  step  = x < last ? 1 : -1;
  p    += 4;
  if (x == 0 || x == VIEW_WIDTH)
  { /* leave out rows along the edge of the view */
    limit = x;
    if (x)
      x--;
    for (; *p == limit; p++)
      y--;
    if (*p < 0 && last == limit)
      return;
  }
  if (y < 0 || y >= VIEW_HEIGHT)
    return;
  set_colour(state, colour);
  row   = state->paint.view + y * ROW_WORDS;
  x    -= step;
  done  = draw_steps(row, p, &x, y + 1, state->paint.colour);

  /* The end of the line, or where it meets the edge of the view. */
  p       += done;
  row     -= done * ROW_WORDS;
  is_last  = 0;
  for (y -= done; y >= 0; y--, row -= ROW_WORDS)
  {
    next = next_x(&p, last, &is_last);
    if (next == NO_MORE)
      return;
    if (x != next)
    {
      x += step;
      if (x < 0 || x >= VIEW_WIDTH)
        return;
    }
    /* If the next place is not ahead, the line runs to the edge. */
    is_out = step > 0 ? next < x || next >= VIEW_WIDTH : next > x || next < 0;
    end    = !is_out ? next : step > 0 ? VIEW_WIDTH - 1 : 0;
    if (step > 0)
      fill_span(row, x, end + 1, state->paint.colour);
    else
      fill_span(row, end, x + 1, state->paint.colour);
    if (is_out)
      return;
    x = next;
  }
}

/**
 * renderTrackSurface: Draw the surface of the road
 *
 * Draws from section to current, with a line across the road where one is
 * marked.
 */
static void surface(scrstate_t *state)
{
  state->paint.barrier = state->paint.section;
  if (state->sections[state->paint.section].line[CROSS] == NO_LINE)
    return;
  set_colour(state,
             state->sections[state->paint.section].flags & 0x20  ? 0
             : state->sections[state->paint.section].segment & 1 ? 2
                                                                 : 1);
  fill_road(state, state->paint.section, CROSS, RIGHT, LEFT, SURFACE);
  if (state->sections[state->paint.section].flags & 1)
    draw_edge(state, state->sections[state->paint.section].line[CROSS], SIDE);
}

/**
 * renderLeftBarrier: Draw a side of the road
 *
 * Fills the side, then draws its posts. Serves renderRightBarrier and the two
 * routines for their edges as well.
 *
 * \param[in] kind LEFT_SIDE or RIGHT_SIDE.
 */
static void side(scrstate_t *state, int kind)
{
  int post; /* which line of a section is the post */
  int s;    /* section */

  post                 = kind == LEFT_SIDE ? RIGHT_POST : LEFT_POST;
  state->paint.barrier = state->paint.section;
  for (s = state->paint.section;
       state->sections[s].line[post] == NO_LINE && s > state->paint.current;)
    s--;
  if (s > state->paint.current)
  {
    state->paint.barrier = s;
    set_colour(state, side_colour(state, s));
    if (kind == LEFT_SIDE)
      fill_road(state, s, post, RIGHT_GROUND, RIGHT, kind);
    else
      fill_road(state, s, post, LEFT, LEFT_GROUND, kind);
  }
  for (s = state->paint.section; s != state->paint.current; s--)
  {
    if (state->sections[s].colour & 0x80 || state->sections[s].colour == 3)
      continue;
    draw_edge(state, state->sections[s].line[post], state->paint.trim);
  }
}

/**
 * renderLeftRoadEdge: Draw an edge of the road
 *
 * Serves renderRightRoadEdge as well.
 *
 * \param[in] line LEFT or RIGHT.
 * \param[in] from Farthest section to draw.
 */
static void road_edge(scrstate_t *state, int line, int from)
{
  for (; from != state->paint.current; from--)
    if (!(state->sections[from].colour & 0x80))
      draw_edge(state,
                state->sections[from].line[line],
                state->sections[from].colour);
}

/**
 * renderLeftTrackSidePanel: Draw a side of a far section
 *
 * Serves renderRightTrackSidePanel as well.
 *
 * \param[in] kind LEFT_SIDE or RIGHT_SIDE.
 */
static void far_side(scrstate_t *state, int kind)
{
  const road_section_t *s; /* section */

  s = &state->sections[state->paint.section];
  if (kind == LEFT_SIDE)
  {
    quad(state,
         s->line[RIGHT_GROUND],
         s[-1].line[RIGHT_POST],
         s->line[RIGHT],
         s->line[RIGHT_POST],
         side_colour(state, state->paint.section));
  }
  else
  {
    quad(state,
         s->line[LEFT_GROUND],
         s->line[LEFT_POST],
         s->line[LEFT],
         s[-1].line[LEFT_POST],
         side_colour(state, state->paint.section));
  }
}

/* ----------------------------------------------------------------------- */

/**
 * renderOpponentCar: Draw the opponent's car
 *
 * Draws it once the road behind it is drawn, with its shadow. Does nothing if
 * it is behind the player, too near or too far.
 */
static void opponent(scrstate_t *state)
{
  static const u8 parts[][5] = {
      {24, 25, 26, 27, BLACK},
      {28, 29, 30, 31, BLACK},
      {8, 14, 4, 12, 12},
      {6, 15, 10, 13, 12},
      {4, 5, 6, 7, 10},
      {14, 9, 15, 5, 15},
      {12, 7, 13, 11, 9},
      {16, 17, 18, 19, BLACK},
      {20, 21, 22, 23, BLACK},
  };
  const u32 *line; /* lines of the car */
  int        i;    /* part of the car */

  if (state->paint.current > state->opponent_section)
    return;
  state->opponent_section = -1;
  if (NEGATIVE(state->opponent_ahead_flag) || state->opponent_distance < 10)
    return;
  if (state->opponent_distance >= 0xc80 && state->opponent_distance < 0x8000)
    return;
  build_opponent(state);
  line                = state->opponent_lines;
  state->paint.is_car = 1;
  if (!state->curve_smoothing_flag &&
      state->opponent_lateral_position >= 0x1c &&
      state->opponent_lateral_position <= 0xe4)
    quad(state, line[32], line[33], line[34], line[35], 5); /* its shadow */
  for (i = 0; i < (int)(sizeof(parts) / sizeof(*parts)); i++)
    quad(state,
         line[parts[i][0]],
         line[parts[i][1]],
         line[parts[i][2]],
         line[parts[i][3]],
         parts[i][4]);
  state->paint.is_car = 0;
}

/* ----------------------------------------------------------------------- */

/**
 * renderTrackFar: Draw the far sections of the road
 *
 * Draws from the farthest section to the nearest. The side to draw first
 * depends on where the car is.
 */
static void far_road(scrstate_t *state)
{
  int first; /* side to draw first */

  first = state->rendering_order_mode && state->offset_from_road_center < 0
              ? LEFT_SIDE
              : RIGHT_SIDE;
  for (state->paint.section = state->section_count - 1;
       state->paint.section >= state->far_section;
       state->paint.section--)
  {
    state->paint.current = state->paint.section - 1;
    far_side(state, first);
    if (!state->rendering_order_mode)
      far_side(state, LEFT_SIDE);
    surface(state);
    opponent(state);
    if (state->rendering_order_mode)
      far_side(state, first ^ LEFT_SIDE ^ RIGHT_SIDE);
  }
}

/**
 * renderTrackNear: Draw the near sections of the road
 *
 * Joins sections which are marked to go with the next. From beside the road,
 * the near side hides part of the surface.
 *
 * \param[in] lowest Nearest section to draw.
 */
static void near_road(scrstate_t *state, int lowest)
{
  int is_left; /* whether the car is left of the middle */

  is_left              = state->offset_from_road_center < 0;
  state->paint.section = state->far_section - 1;
  if (state->paint.section < 2)
    return;
  for (; state->paint.section > 0; state->paint.section = state->paint.current)
  {
    state->paint.current = state->paint.section - 1;
    while (state->paint.current > 0 &&
           state->sections[state->paint.current].flags & 0x80)
      state->paint.current--;
    if (state->paint.current < lowest)
      return;
    if (!state->rendering_order_mode)
    {
      side(state, RIGHT_SIDE);
      side(state, LEFT_SIDE);
      surface(state);
      road_edge(state, LEFT, state->paint.section);
      road_edge(state, RIGHT, state->paint.section);
      opponent(state);
      continue;
    }
    side(state, is_left ? LEFT_SIDE : RIGHT_SIDE);
    surface(state);
    road_edge(state, is_left ? RIGHT : LEFT, state->paint.section);
    opponent(state);
    side(state, is_left ? RIGHT_SIDE : LEFT_SIDE);
    road_edge(state,
              is_left ? LEFT : RIGHT,
              state->race_start_timer ? state->paint.section
                                      : state->paint.barrier);
  }
}

/**
 * renderHorizon: Draw the ground and the sky
 *
 * Fills the rows above and below the horizon, then the part of each row that
 * it crosses.
 */
static void horizon(scrstate_t *state)
{
  int        i;        /* point */
  const int *line;     /* horizon */
  int        is_right; /* whether the ground is to the right of the horizon */
  int        y;        /* row, counted from 1 */
  u32       *row;      /* start of the row */

  for (i = 2; i < 4; i++)
  {
    state->coordinate_lookup_table[i] = i == 2 ? -0x500 : 0x500;
    state->transformed_vertex_bounds[i] =
        W(-(state->viewport_center_y >> 3) - 8);
    roll_point(state, i);
  }
  line = LINE_AT(state, draw_line(state, 2, 3, 1));
  if ((unsigned)line[0] > VIEW_HEIGHT || (unsigned)line[1] > VIEW_HEIGHT)
    return;
  set_colour(state, GROUND);
  fill_rows(state, line[1], VIEW_HEIGHT);
  set_colour(state, SKY);
  fill_rows(state, 0, line[1]);
  is_right = W(state->transformed_vertex_bounds[3] -
               state->transformed_vertex_bounds[2]) >= 0;
  y        = line[0];
  row      = state->paint.view + (y - 1) * ROW_WORDS;
  for (line += 4; y > 0 && *line >= 0; line++, y--, row -= ROW_WORDS)
  {
    if (is_right)
      fill_span(row, *line, VIEW_WIDTH, state->paint.colour);
    else
      fill_span(row, 0, *line, state->paint.colour);
  }
}

#define MOUNTAINS 0x5b388 /* trackMountainCountsAnglesAndIndices */

/* mountainSilhouetteTable: a shape, and the numbers to fill in where it has
 * none */
#define SHAPE(shape, data) {0x##shape, 0x##data}
static const u32 silhouettes[][2] = {
    SHAPE(5b09e, 5b18a), SHAPE(5b09e, 5b194), SHAPE(5b09e, 5b19e),
    SHAPE(5b09e, 5b1a8), SHAPE(5b09e, 5b1b2), SHAPE(5b09e, 5b1bc),
    SHAPE(5b09e, 5b1c6), SHAPE(5b09e, 5b1d0), SHAPE(5b09e, 5b1da),
    SHAPE(5b09e, 5b1e4), SHAPE(5b09e, 5b1ee), SHAPE(5b09e, 5b1f8),
    SHAPE(5b09e, 5b202), SHAPE(5b09e, 5b20c), SHAPE(5b0c0, 5b202),
    SHAPE(5b0c0, 5b20c), SHAPE(5b0e8, 5b236), SHAPE(5b0e8, 5b248),
    SHAPE(5b0e8, 5b25a), SHAPE(5b0e8, 5b26c), SHAPE(5b132, 5b27e),
    SHAPE(5b132, 5b28c), SHAPE(5b132, 5b29a), SHAPE(5b132, 5b2a8),
    SHAPE(5b168, 5b18a),
};

/**
 * Read a word
 *
 * Reads a big-endian word and steps over it.
 *
 * \param[in,out] p Place to read from.
 *
 * \return          Word, sign-extended.
 */
static int next_word(const u8 **p)
{
  *p += 2;
  return W((*p)[-2] << 8 | (*p)[-1]);
}

/**
 * Read a word of a shape
 *
 * Takes the next word of the data instead where the shape has a negative one.
 *
 * \param[in,out] shape Place in the shape.
 * \param[in,out] data  Place in the data.
 *
 * \return              Word.
 */
static int shape_word(const u8 **shape, const u8 **data)
{
  int v; /* word of the shape */

  v = next_word(shape);
  return v < 0 ? next_word(data) : v;
}

/**
 * Draw a mountain
 *
 * Places the points, rolls them with the view, draws the lines and fills the
 * faces.
 *
 * \param[in] shape Shape.
 * \param[in] data  Numbers to fill in where the shape has none.
 * \param[in] x     X of the mountain.
 * \param[in] y     Y of the mountain.
 */
static void mountain(
    scrstate_t *state, const u8 *shape, const u8 *data, int x, int y)
{
  int count;     /* points, then lines, then faces left */
  int i;         /* point, then line */
  u32 lines[32]; /* lines of the mountain */
  int colour;    /* colour of a face */
  int sides;     /* number of sides of a face */
  u32 common;    /* outcodes that all the sides share */
  int k;         /* side */
  u32 side[4];   /* lines round a face */

  count = next_word(&shape);
  for (i = 0; i < count; i++)
  {
    state->coordinate_lookup_table[i]   = W(shape_word(&shape, &data) + x);
    state->transformed_vertex_bounds[i] = W(y - shape_word(&shape, &data));
  }
  for (i = 0; i < count; i++)
    roll_point(state, i);
  count = *shape++;
  for (i = 0; i < count; i++, shape += 2)
    lines[i] = draw_line(state, shape[0] / 2, shape[1] / 2, 0);
  for (count = *shape++; count > 0; count--)
  {
    colour = *shape++;
    sides  = *shape++;
    common = ~0u;
    for (k = 0; k < sides; k++)
    {
      side[k]  = lines[*shape++ / 4];
      common  &= side[k];
      if (side[k] == NO_LINE)
        return; /* no room for more lines */
    }
    if (common & OUTCODES)
      continue;
    set_colour(state, colour);
    if (sides == 3)
      fill_triangle(state,
                    LINE_AT(state, side[0]),
                    LINE_AT(state, side[1]),
                    LINE_AT(state, side[2]));
    else
      fill_quad(state,
                LINE_AT(state, side[0]),
                LINE_AT(state, side[1]),
                LINE_AT(state, side[2]),
                LINE_AT(state, side[3]));
  }
}

/**
 * renderMountainHorizon: Draw the mountains
 *
 * Draws those of this track which are in front of the car.
 */
static void mountains(scrstate_t *state)
{
  const u8  *p;          /* mountains of the track */
  int        i;          /* mountain */
  int        angle;      /* angle from the left of the view, $100 in a circle */
  const u32 *silhouette; /* shape and its data */

  p = game_data + MOUNTAINS;
  for (i = *p++ - 1; i >= 0; i--)
  {
    angle = LOW(p[i * 2] - HIGH(state->camera_angle[1]) + 0x1c);
    if (angle >= 0x2c)
      continue;
    silhouette = silhouettes[p[i * 2 + 1]];
    mountain(state,
             game_data + silhouette[0],
             game_data + silhouette[1],
             W((angle - 0x1c) * 256 - (state->camera_angle[1] & 0xfe)) >> 3,
             W(-(state->viewport_center_y >> 3)));
  }
}

/**
 * Draw the view from the car
 *
 * Call it after build_scene.
 *
 * \param[out] view Top left of the view, in a picture.
 */
void paint_scene(scrstate_t *state, u32 *view)
{
  state->paint.view = view;
  state->paint.trim = state->current_player_context ? 0 : 9;
  state->paint.side = state->current_player_context ? 8 : 10;
  horizon(state);
  mountains(state);
  far_road(state);
  near_road(state, 0);
}

/**
 * Draw a segment of the track preview
 *
 * Call it after build_preview_segment.
 *
 * \param[out] view Top left of the view, in a picture.
 */
void paint_preview_segment(scrstate_t *state, u32 *view)
{
  state->paint.view     = view;
  state->paint.trim     = state->current_player_context ? 8 : 9;
  state->paint.side     = state->current_player_context ? 4 : 10;
  state->paint.is_plain = !(state->segment_steering_flags & 0xc0) &&
                          !(state->track_height_difference & 0x40);
  near_road(state, FIRST_PREVIEW_SECTION);
  state->paint.is_plain = 0;
}
