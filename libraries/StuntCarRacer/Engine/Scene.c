/**
 * Scene.c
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
 * The geometry of the road for one picture.
 *
 * Points are numbered as in the original's arrays, divided by two: each
 * cross-section has a left and a right point, and the points on the ground
 * below them are GROUND later. HEIGHT holds the heights, where a negative one
 * means no point. VIEW_X and VIEW_Y hold the places in the view.
 */

#include "StuntCarRacer/Engine/Fast.h"
#include "StuntCarRacer/Engine/Maths.h"
#include "StuntCarRacer/Engine/Opponent.h"
#include "StuntCarRacer/Engine/Position.h"
#include "StuntCarRacer/Engine/Scene.h"
#include "StuntCarRacer/Engine/State.h"
#include "StuntCarRacer/Engine/Track.h"

#ifdef __GNUC__
#define NOINLINE                                                               \
  __attribute__((noinline)) /* keeps a rare case out of the way */
#else
#define NOINLINE
#endif

/* ----------------------------------------------------------------------- */

#define HEIGHT       state->track_segment_data
#define VIEW_X       state->coordinate_lookup_table
#define VIEW_Y       state->transformed_vertex_bounds
#define GROUND       60
#define LAST_X       120 /* transformedCoordinates1 and 2 */
#define GROUND_LEVEL 0x200
#define NONE         (-0x8000)
#define SQUARE       0x800

#define DEPTH_OVERRIDES 0x57730 /* trackSpecificRenderDepthOverrides */

/* ----------------------------------------------------------------------- */

/**
 * Place a point across the view
 *
 * Finds the angle to the point from the car's direction, and keeps its
 * distance for place_y. The track preview is half the size, and flatter.
 *
 * \param[in] point Point.
 * \param[in] x     X relative to the camera.
 * \param[in] y     Distance ahead of the camera.
 */
static void place_x(scrstate_t *state, int point, int x, int y)
{
  polar_t direction; /* angle to the point */

  if (state->scene.is_preview)
  { /* half the size, and flatter */
    y                  >>= 1;
    state->scene.depth   = W(y + 0x3100);
    direction            = angle_of(x >> 1, W((y >> 1) + 0x4900));
  }
  else
  {
    direction          = angle_of(x, y);
    state->scene.depth = magnitude(x, y, direction.ratio);
  }
  VIEW_X[point] =
      W(direction.angle - state->camera_yaw_perspective_offset) >> 3;
}

/**
 * Place a point up the view
 *
 * Finds the angle to the point from the horizontal. Call it after place_x.
 *
 * \param[in] point  Point.
 * \param[in] height Height of the camera above the point.
 */
static void place_y(scrstate_t *state, int point, int height)
{
  VIEW_Y[point] = W(angle_of(height, state->scene.depth).angle -
                    state->viewport_center_y) >>
                  3;
}

/**
 * transformCoordinate: Place a point up the view by its height
 *
 * Uses the height in HEIGHT. Call it after place_x.
 *
 * \param[in] point Point.
 */
static void place_height(scrstate_t *state, int point)
{
  int height; /* height of the camera above the point */

  height = W(state->camera_height_baseline - HEIGHT[point]) >> 2;
  place_y(
      state, point, state->scene.is_preview ? scale(height, 0x4c1b) : height);
}

/**
 * applyScreenSpaceRotation: Roll a point with the view
 *
 * Turns the point by the roll of the car and measures it from the top left of
 * the view.
 *
 * \param[in] point Point.
 */
void roll_point(scrstate_t *state, int point)
{
  int x; /* x before the roll */
  int y; /* y before the roll */

  x = VIEW_X[point];
  y = VIEW_Y[point];
  VIEW_X[point] =
      W((W(scale(x, state->matrix[17]) + scale(y, state->matrix[16])) >> 2) +
        VIEW_WIDTH / 2);
  VIEW_Y[point] =
      W((W(scale(y, state->matrix[17]) - scale(x, state->matrix[16])) >> 2) +
        VIEW_HEIGHT / 2);
}

/* ----------------------------------------------------------------------- */

enum
{
  BELOW    = 1,
  ABOVE    = 2,
  RIGHT_OF = 4,
  LEFT_OF  = 8
};

/**
 * Find the side on which an x leaves the view
 *
 * Makes an outcode of one direction.
 *
 * \param[in] x X.
 *
 * \return      Zero, LEFT_OF or RIGHT_OF.
 */
static int outcode_x(int x)
{
  return (unsigned)x < VIEW_WIDTH ? 0 : x < 0 ? LEFT_OF : RIGHT_OF;
}

/**
 * Find the side on which a y leaves the view
 *
 * Makes an outcode of one direction.
 *
 * \param[in] y Y.
 *
 * \return      Zero, ABOVE or BELOW.
 */
static int outcode_y(int y)
{
  return (unsigned)y < VIEW_HEIGHT ? 0 : y < 0 ? ABOVE : BELOW;
}

/**
 * Limit a value
 *
 * Keeps it between zero and the limit.
 *
 * \param[in] v     Value.
 * \param[in] limit Highest value.
 *
 * \return          Limited value.
 */
static int limited(int v, int limit)
{
  return v < 0 ? 0 : v > limit ? limit : v;
}

/**
 * Find how far a line goes
 *
 * This is the distance in one direction while the line goes some way in the
 * other.
 *
 * \param[in] distance Distance in the other direction.
 * \param[in] run      Length of the line in the other direction.
 * \param[in] rise     Length of the line in this direction.
 *
 * \return             Distance, without a sign.
 */
static int part(int distance, int run, int rise)
{
  run  = absolute(run);
  rise = absolute(rise);
  if (run == rise)
    return distance;
  if (run > rise)
    return ((unsigned)rise << 16) / run * distance >> 16;
  if (distance >= run)
    return rise;
  return ((unsigned)distance << 16) / run * rise >> 16;
}

/**
 * Move an end to the top or bottom of the view
 *
 * Serves an end that is above or below the view.
 *
 * \param[in,out] y      Y of the end.
 * \param[in]     across Length of the line across.
 * \param[in]     down   Length of the line down.
 * \param[in]     x      X of the end.
 *
 * \return               New x of the end.
 */
static int clip_y(int *y, int across, int down, int x)
{
  int opposite; /* whether x falls as y moves */
  int v;        /* change of x */

  opposite = (across ^ down) < 0;
  if (*y < 0)
  {
    v  = part(W(-*y), down, across);
    *y = 0;
  }
  else
  {
    v        = part(*y - VIEW_HEIGHT, down, across);
    *y       = VIEW_HEIGHT;
    opposite = !opposite;
  }
  return W(opposite ? x - v : x + v);
}

/**
 * Move an end to the left or right of the view
 *
 * Serves an end that is beside the view.
 *
 * \param[in,out] x      X of the end.
 * \param[in]     across Length of the line across.
 * \param[in]     down   Length of the line down.
 * \param[in]     y      Y of the end.
 *
 * \return               New y of the end.
 */
static int clip_x(int *x, int across, int down, int y)
{
  int opposite; /* whether y falls as x moves */
  int v;        /* change of y */

  opposite = (across ^ down) < 0;
  if (*x < 0)
  {
    v  = part(W(-*x), across, down);
    *x = 0;
  }
  else
  {
    v        = part(*x - VIEW_WIDTH, across, down);
    *x       = VIEW_WIDTH;
    opposite = !opposite;
  }
  return W(opposite ? y - v : y + v);
}

/**
 * outputClippedLine: Replace a line wholly outside the view
 *
 * Makes a line along the edge of the view instead.
 *
 * \param[out] line    Place for the line.
 * \param[in]  outcode Outcodes that both ends share.
 * \param[in]  x1      X of the lower end.
 * \param[in]  y1      Y of the lower end.
 * \param[in]  x2      X of the upper end.
 * \param[in]  y2      Y of the upper end.
 *
 * \return             Flags of the line, in the top byte.
 */
static u32 outside_line(
    scrstate_t *state, int *line, int outcode, int x1, int y1, int x2, int y2)
{
  int *p; /* next word of the line */
  int  x; /* edge of the view */
  int  n; /* rows left */

  line[2] = limited(x1, VIEW_WIDTH);
  line[3] = limited(x2, VIEW_WIDTH);
  p       = line + 4;
  if (outcode & BELOW)
  {
    line[0] = line[1] = VIEW_HEIGHT;
  }
  else if (outcode & ABOVE)
  {
    line[0] = line[1] = 0;
  }
  else
  {
    line[0] = limited(y1, VIEW_HEIGHT);
    line[1] = limited(y2, VIEW_HEIGHT);
    x       = outcode & RIGHT_OF ? VIEW_WIDTH : 0;
    for (n = line[0] - line[1]; n > 0; n--)
      *p++ = x;
  }
  *p++            = LINE_END;
  state->line_end = p - state->line_buffer;
  return (u32)(LINE_OUTSIDE | outcode) << 24;
}

/**
 * List the pixels of a line
 *
 * Writes the last part of the line's entry: its x at both ends, then the x on
 * each row.
 *
 * \param[out] line Place for the line.
 * \param[out] p    Place for the first number.
 * \param[in]  x1   X of the lower end.
 * \param[in]  x2   X of the upper end.
 * \param[in]  down Rows to go.
 *
 * \return          Place after the last number.
 */
static inline int *follow_line(int *line, int *p, int x1, int x2, int down)
{
  int across; /* columns to go */
  int step;   /* direction across */

  line[2] = x1;
  line[3] = x2;
  across  = x2 - x1;
  step    = 1;
  if (across < 0)
  {
    step   = -1;
    across = -across;
  }
  return across >= down ? line_across(p, x1, step, across, down)
                        : line_down(p, x1, step, across, down);
}

/**
 * Make a line that is not all inside the view
 *
 * The rest of draw_line(), kept apart so that the usual line is quick.
 *
 * \param[in] result       Place of the line and its flags.
 * \param[in] x1           X of the lower end.
 * \param[in] y1           Y of the lower end.
 * \param[in] x2           X of the upper end.
 * \param[in] y2           Y of the upper end.
 * \param[in] whole_height As for draw_line().
 *
 * \return                 Line.
 */
static NOINLINE u32 clipped_line(scrstate_t *state,
                                 u32         result,
                                 int         x1,
                                 int         y1,
                                 int         x2,
                                 int         y2,
                                 int         whole_height)
{
  int *line;   /* start of the line */
  int *p;      /* next word of the line */
  int  code1;  /* outcode of the lower end */
  int  code2;  /* outcode of the upper end */
  int  tail;   /* rows to add at the top */
  int  tail_x; /* x on those rows */
  int  old;    /* y before clipping */

  line  = state->line_buffer + state->line_end;
  p     = line + 4;
  code1 = outcode_x(x1) | outcode_y(y1);
  code2 = outcode_x(x2) | outcode_y(y2);
  if (code1 & code2)
    return result | outside_line(state, line, code1 & code2, x1, y1, x2, y2);
  if (code1 & (ABOVE | BELOW))
  {
    x1    = clip_y(&y1, W(x2 - x1), W(y2 - y1), x1);
    code1 = outcode_x(x1);
    if (code1 & code2)
      return result | outside_line(state, line, code1 & code2, x1, y1, x2, y2);
  }
  if (code2 & (ABOVE | BELOW))
  {
    x2    = clip_y(&y2, W(x2 - x1), W(y2 - y1), x2);
    code2 = outcode_x(x2);
    if (code1 & code2)
      return result | outside_line(state, line, code1 & code2, x1, y1, x2, y2);
  }
  line[0] = y1;
  line[1] = y2;
  tail = tail_x = 0;
  if (code1)
  {
    old = y1;
    y1  = clip_x(&x1, W(x2 - x1), W(y2 - y1), y1);
    if (whole_height)
      line[0] = y1;
    else
      for (; old > y1; old--)
        *p++ = x1;
  }
  if (code2)
  {
    old = y2;
    y2  = clip_x(&x2, W(x2 - x1), W(y2 - y1), y2);
    if (whole_height)
      line[1] = y2;
    else
      tail = y2 - old;
    tail_x = x2;
  }
  p = follow_line(line, p, x1, x2, W(y1 - y2));
  for (; tail > 0; tail--)
    *p++ = tail_x;
  *p++            = LINE_END;
  state->line_end = p - state->line_buffer;
  return result;
}

/**
 * drawClippedLine: Make a line between two points
 *
 * Lists the x on each row of the line. Where the line leaves by the side, the
 * rows beyond follow the edge of the view, unless whole_height is set.
 *
 * \param[in] from         Point at the first end.
 * \param[in] to           Point at the second end.
 * \param[in] whole_height Non-zero to leave out the rows beyond the sides, as
 *                         lineDrawingModeFlag does.
 *
 * \return                 Line, or NO_LINE if there is no room.
 */
u32 draw_line(scrstate_t *state, int from, int to, int whole_height)
{
  u32  result; /* place of the line and its flags */
  int *line;   /* start of the line */
  int *p;      /* next word of the line */
  int  x1;     /* x of the lower end */
  int  y1;     /* y of the lower end */
  int  x2;     /* x of the upper end */
  int  y2;     /* y of the upper end */
  int  swap;   /* value being exchanged */

  if (state->line_end >= LINE_WORDS && !whole_height)
    return NO_LINE;
  result = state->line_end;
  line   = state->line_buffer + state->line_end;
  x1     = VIEW_X[from];
  y1     = VIEW_Y[from];
  x2     = VIEW_X[to];
  y2     = VIEW_Y[to];
  if (y1 < y2)
  {
    swap    = y1;
    y1      = y2;
    y2      = swap;
    swap    = x1;
    x1      = x2;
    x2      = swap;
    result |= (u32)LINE_SWAPPED << 24;
  }
  if (((x1 | x2) & -VIEW_WIDTH) | ((y1 | y2) & -VIEW_HEIGHT))
    return clipped_line(state, result, x1, y1, x2, y2, whole_height);
  line[0]         = y1;
  line[1]         = y2;
  p               = follow_line(line, line + 4, x1, x2, y1 - y2);
  *p++            = LINE_END;
  state->line_end = p - state->line_buffer;
  return result;
}

/**
 * Make a line if both points exist
 *
 * Serves the edges and posts of the road.
 *
 * \param[in] from Point at the first end.
 * \param[in] to   Point at the second end.
 *
 * \return         Line, or NO_LINE.
 */
static u32 line_between(scrstate_t *state, int from, int to)
{
  return HEIGHT[from] < 0 || HEIGHT[to] < 0 ? NO_LINE
                                            : draw_line(state, from, to, 0);
}

/* ----------------------------------------------------------------------- */

/**
 * setupTrackGeometryForFrame2: Load the heights of a segment
 *
 * Loads the cross-sections from start. Those beyond the limit of the view are
 * left out unless the track marks them. Marks those where the height changes
 * much.
 *
 * \param[in] start         First cross-section.
 * \param[in] third_segment Non-zero for the third segment from the car.
 */
static void load_heights(scrstate_t *state, int start, int third_segment)
{
  const u8 *left;     /* heights of the left points */
  const u8 *right;    /* heights of the right points */
  int       is_long;  /* whether a height is two bytes */
  int       limit;    /* cross-sections within the limit of the view */
  int       last;     /* last cross-section */
  int       i;        /* cross-section */
  int       point;    /* left point of the cross-section */
  int       height;   /* height of the left point */
  int       previous; /* height of the one before */

  left    = edge_heights(state, 0);
  right   = edge_heights(state, 1);
  is_long = NEGATIVE(state->geometry_format_flag);
  limit   = W(0x2e - state->visibility_accumulator);
  limit   = limit < 0 ? 0 : LOW(limit);
  state->visibility_accumulator =
      (state->visibility_accumulator + state->track_mode_parameter) & 0xffff;
  last = state->max_segment_index >> 1;
  state->segment_processed_flags[last * 4] =
      state->current_segment_index == state->lap_approach_segment;
  for (i = start; i <= last; i++)
  {
    point = i * 2;
    if (NEGATIVE(left[is_long ? i * 2 : i]))
    {
      state->segment_processed_flags[i * 4] = 0;
    }
    else if (i && i < last && i >= limit)
    {
      HEIGHT[point] = HEIGHT[point + 1] = NONE;
      continue;
    }
    height = HEIGHT[point] =
        W(stored_height(left, is_long, i) + state->segment_bezier_offset1);
    HEIGHT[point + 1] =
        W(stored_height(right, is_long, i) + state->segment_bezier_offset2);
    if (i == 0 || NEGATIVE(state->segment_processed_flags[i * 4]))
      continue;
    previous = HEIGHT[point - 2];
    if (previous < 0)
    {
      if (!third_segment)
        continue;
      previous = W(stored_height(left, is_long, i - 1) +
                   state->segment_bezier_offset1);
    }
    if (absolute(W(height - previous)) >= 0x280)
      state->segment_processed_flags[i * 4] |= 0x20;
  }
  if (!segment_point_is_kept(state, last))
    return;
  state->segment_processed_flags[last * 4] = 0x80;
  if (state->track_mode_parameter >= limit)
    HEIGHT[last * 2] = HEIGHT[last * 2 + 1] = NONE;
}

/**
 * Find a point on the edge of the road
 *
 * Finds its place in the track data.
 *
 * \param[in] point Point.
 *
 * \return          X and y of the point, big-endian.
 */
static const u8 *edge_point(scrstate_t *state, int point)
{
  const u8 *p;      /* shape of the segment */
  int       offset; /* place of the point in the shape */

  p      = geometry(state->geometry_database_offset);
  offset = p[0] + 7;
  if (state->reverse_direction_flag)
    offset += (state->track_segment_limit - 1) * 4 - point * 4;
  else
    offset += point * 4;
  return p + LOW(offset);
}

/**
 * checkTrackEdgeVisibility: Add the point below an edge
 *
 * The wall below an edge is seen when the road bends away from it. Then the
 * point on the ground is needed as well.
 *
 * \param[in] point    Point on the edge.
 * \param[in] previous Last left and right points, or -1.
 */
static void add_ground_point(scrstate_t *state, int point, const int *previous)
{
  int side;   /* 1 for the right edge */
  int before; /* last point on this edge */
  int bend;   /* how far the edge goes inwards */

  side   = point & 1;
  before = previous[side];
  if (before < 0)
  {
    if (!state->scene.is_preview &&
        (!state->off_road_side_flags ||
         ((state->off_road_side_flags ^ point << 1) & 2)))
      return;
  }
  else
  {
    if (before < 2 && !state->scene.is_preview)
      before = LAST_X + side;
    bend = side ? W(VIEW_X[point] - VIEW_X[before])
                : W(VIEW_X[before] - VIEW_X[point]);
    if (bend < 0)
      return;
  }
  HEIGHT[GROUND + point] = GROUND_LEVEL;
  VIEW_X[GROUND + point] = VIEW_X[point];
  place_height(state, GROUND + point);
  roll_point(state, GROUND + point);
}

/**
 * transformTrackSegmentCoordinates: Place the points of a segment
 *
 * Places the points of the current segment in the view, with the ground points
 * that its walls need.
 *
 * \param[in]     start         First cross-section.
 * \param[in,out] previous      Last left and right points, or -1.
 * \param[in]     third_segment Non-zero for the third segment from the car.
 */
static void place_segment(scrstate_t *state,
                          int         start,
                          int        *previous,
                          int         third_segment)
{
  int       first; /* first point in front of the car */
  int       limit; /* number of points */
  int       point; /* point */
  const u8 *p;     /* point in the track data */
  int       x;     /* x of the point */
  int       y;     /* y of the point */

  load_segment_configuration(state, state->current_segment_index);
  transform_segment(state, state->current_segment_index);
  state->track_height_difference =
      LOW(state->camera_rotation_flags - state->segment_slope_flags);
  load_heights(state, start, third_segment);
  first = state->rendering_loop_index >> 1;
  limit = state->track_segment_limit;
  if (first)
  {
    state->scene.near_height[0] = HEIGHT[first - 2];
    state->scene.near_height[1] = HEIGHT[first - 1];
  }
  for (point = start * 2; point < limit; point++)
  {
    if (HEIGHT[point] < 0)
      continue;
    HEIGHT[GROUND + point] = NONE;
    if (point < first)
    {
      HEIGHT[point] = NONE;
      continue;
    }
    p = edge_point(state, point);
    centre_transform(state, word_at(p), word_at(p + 2), &x, &y);
    place_x(state, point, x, y);
    place_height(state, point);
    if (state->off_track_state_flags & 0x40 && absolute(VIEW_X[point]) >= 0xc00)
      HEIGHT[point] = NONE;
    else
      add_ground_point(state, point, previous);
    previous[point & 1] = point;
  }
  x                  = VIEW_X[previous[0] < 0 ? 0x40 : previous[0]];
  VIEW_X[LAST_X + 1] = VIEW_X[previous[1] < 0 ? 0x40 : previous[1]];
  VIEW_X[LAST_X]     = x;
  for (point = start * 2; point < limit; point++)
    if (HEIGHT[point] >= 0)
      roll_point(state, point);
  state->scene.last_point = previous[0];
}

/**
 * processTrackVertexWithCharacteristics: Place a point on the ground
 *
 * Places the one below a point on the edge of the road.
 *
 * \param[in] point Point on the edge.
 */
static void place_ground_point(scrstate_t *state, int point)
{
  HEIGHT[GROUND + point] = GROUND_LEVEL;
  find_road_edges(state, point >> 1);
  place_x(state,
          GROUND + point,
          state->track_coordinates_x[point & 1],
          state->track_coordinates_y[point & 1]);
  place_height(state, GROUND + point);
  roll_point(state, GROUND + point);
}

/**
 * processTrackSurfaceVisibility: Close the walls along an edge
 *
 * Goes from far to near and adds the ground point that each stretch of wall
 * needs at its near end.
 *
 * \param[in] point Farthest point on the edge.
 */
static void close_walls(scrstate_t *state, int point)
{
  int first;   /* first point in front of the car */
  int side;    /* 1 for the right edge */
  int in_wall; /* whether a wall is open */
  int needed;  /* whether the farthest point needs a ground point */

  first   = state->rendering_loop_index >> 1;
  side    = point & 1;
  in_wall = 0;
  if (HEIGHT[point] >= 0)
  {
    if (HEIGHT[GROUND + point] >= 0)
    {
      in_wall = 1;
    }
    else
    {
      if (point - side == first)
        needed = state->off_road_side_flags &&
                 ((state->offset_from_road_center >> 14 ^ point << 1) & 2);
      else
        needed =
            state->far_points[state->far_start[state->current_segment_index]] &
            (side ? 0x4000 : 0x8000);
      if (needed)
        goto add;
    }
  }
  for (;;)
  {
    point -= 2;
    if (point < 0)
      return;
    if (HEIGHT[point] < 0)
      continue;
    if (!in_wall)
    {
      if (HEIGHT[GROUND + point] < 0)
        continue;
      state->segment_processed_flags[(point >> 1) * 4] |= 0x40;
      in_wall                                           = 1;
      continue;
    }
    if (HEIGHT[GROUND + point] >= 0)
      continue;
    if (point < first)
      return;
  add:
    place_ground_point(state, point);
    state->segment_processed_flags[(point >> 1) * 4] |= 0x40;
    point                                            -= 2;
    if (point < 0)
      break;
    /* As after a stretch of no wall, but this point is the next to look at. */
    in_wall  = 0;
    point   += 2;
  }
  /* The wall goes on in the segment before, whose last post was not listed. */
  if (state->section_count > 1)
    state->sections[state->section_count - 1]
        .line[side ? RIGHT_POST : LEFT_POST] =
        draw_line(state, GROUND + side, side, 0);
}

/**
 * processTrackVisibility: Close the walls of a segment
 *
 * Does so along both edges.
 */
static void place_walls(scrstate_t *state)
{
  close_walls(state, state->track_segment_limit - 2);
  close_walls(state, state->track_segment_limit - 1);
}

/**
 * renderBarrierPost: Make a line to the first cross-section
 *
 * Makes the part of an edge from the cross-section behind the car to the first
 * in front of it. The near end is moved on until it leaves the view.
 *
 * \param[in] point Point of the first cross-section.
 *
 * \return          Line, or NO_LINE.
 */
static u32 near_line(scrstate_t *state, int point)
{
  int side;     /* 1 for the right edge */
  int fraction; /* place of the car between the cross-sections */
  int x;        /* x of the near end */
  int y;        /* y of the near end */
  int dx;       /* step across to leave the view */
  int dy;       /* step down to leave the view */

  if (point >= GROUND && HEIGHT[point] < 0)
    return NO_LINE;
  if (outcode_x(VIEW_X[point]) || outcode_y(VIEW_Y[point]))
    return NO_LINE;

  side     = point & 1;
  fraction = LOW(state->track_progression_offset);
  find_road_edges(state, HIGH(state->track_progression_offset));
  interpolate_point(state, 4, side, side + 2, fraction, 0);
  if (point >= GROUND)
    HEIGHT[point - 2] = GROUND_LEVEL;
  else
    HEIGHT[point - 2] =
        W(state->scene.near_height[side] +
          scale(W(HEIGHT[point] - state->scene.near_height[side]),
                fraction << 7));
  point -= 2;
  place_x(state,
          point,
          state->track_coordinates_x[4],
          state->track_coordinates_y[4]);
  place_height(state, point);
  if (HEIGHT[point] >= 0)
    roll_point(state, point);

  /* Make it leave the view. */
  x  = VIEW_X[point];
  y  = VIEW_Y[point];
  dx = W(x - VIEW_X[point + 2]);
  dy = W(y - VIEW_Y[point + 2]);
  if (!dx && !dy)
    dy = 1;
  while (!outcode_x(x) && !outcode_y(y))
  {
    x = W(x + dx);
    y = W(y + dy);
  }
  VIEW_X[point] = x;
  VIEW_Y[point] = y;
  return draw_line(state, point + 2, point, 0);
}

/**
 * processRenderData: Add the lines nearest to the car
 *
 * Adds the four long edges of the first section.
 */
static void add_near_lines(scrstate_t *state)
{
  int first; /* first point in front of the car */

  first                         = state->rendering_loop_index >> 1;
  state->sections[1].line[LEFT] = first ? near_line(state, first) : NO_LINE;
  state->sections[1].line[RIGHT] =
      first ? near_line(state, first + 1) : NO_LINE;
  state->sections[1].line[LEFT_GROUND] =
      first ? near_line(state, GROUND + first) : NO_LINE;
  state->sections[1].line[RIGHT_GROUND] =
      first ? near_line(state, GROUND + first + 1) : NO_LINE;
}

/**
 * calculateRenderDepth: Place the opponent among the sections
 *
 * The opponent is drawn after this section.
 */
static void place_opponent_in_queue(scrstate_t *state)
{
  state->opponent_section = state->section_count - 1;
  if (state->min_boundary_distance >= -0x100 &&
      !(state->sections[state->opponent_section].flags & 0x20))
    state->opponent_section--;
}

/**
 * adjustCoordinateBoundsFromCenter: Lower points far to either side
 *
 * Changes the two points of a cross-section.
 *
 * \param[in] point Left point.
 */
static void bend_down(scrstate_t *state, int point)
{
  int i;    /* 1 for the right point */
  int over; /* distance beyond the part that stays level */

  for (i = 0; i < 2; i++)
  {
    over = absolute(W(VIEW_X[point + i] - VIEW_WIDTH / 2)) - 0xa0;
    if (over >= 0)
      VIEW_Y[point + i] = W(VIEW_Y[point + i] + (over >> 3));
  }
}

/**
 * Choose the colour of the edges
 *
 * Depends on the distance. Bit 7 means that no edges are drawn.
 *
 * \param[in] alternate Non-zero for every other cross-section.
 *
 * \return              Colour.
 */
static int road_colour(scrstate_t *state, int alternate)
{
  int distance; /* cross-sections from the car */

  distance = (s8)state->segment_depth_counter;
  if (distance >= 0x2c)
    return 0x8b;
  if (alternate)
    return 3;
  return distance < 0x26 ? 9 : distance < 0x2a ? 10 : 11;
}

/**
 * Make the four long edges of a section
 *
 * The original does each of these with its own code.
 *
 * \param[out] s        Section.
 * \param[in]  point    Left point of its far end.
 * \param[in]  previous Left point of its near end.
 */
static void add_edges(scrstate_t     *state,
                      road_section_t *s,
                      int             point,
                      int             previous)
{
  s->line[LEFT]        = line_between(state, point, previous);
  s->line[RIGHT]       = line_between(state, point + 1, previous + 1);
  s->line[LEFT_GROUND] = line_between(state, GROUND + point, GROUND + previous);
  s->line[RIGHT_GROUND] =
      line_between(state, GROUND + point + 1, GROUND + previous + 1);
}

/**
 * drawTrackSegmentWireframe: Make the posts of a section
 *
 * This is the first part of the original routine.
 *
 * \param[out] s     Section.
 * \param[in]  point Left point of its far end.
 */
static void add_posts(scrstate_t *state, road_section_t *s, int point)
{
  s->line[LEFT_POST]  = line_between(state, point, GROUND + point);
  s->line[RIGHT_POST] = line_between(state, GROUND + point + 1, point + 1);
}

/**
 * generateTrackEdgeLines: List the sections of a segment
 *
 * Makes the lines of each section and places the opponent among them. Serves
 * processTrackSegments as well, where is_first is set: that one has its edges
 * already, from add_near_lines.
 *
 * \param[in] point    Left point of the first cross-section.
 * \param[in] is_first Non-zero for the segment with the car.
 */
static void add_sections(scrstate_t *state, int point, int is_first)
{
  int             previous;  /* left point of the last cross-section */
  road_section_t *s;         /* section */
  int             alternate; /* whether this is every other cross-section */
  int             flags;     /* flags of the cross-section */

  state->scene.opponent_point = 0x7f;
  if (state->opponent_rear_segment == state->current_segment_index)
    state->scene.opponent_point =
        LOW(HIGH(state->opponent_rear_distance) << 2) >> 1;
  if (!is_first && !state->scene.opponent_point)
  {
    state->scene.opponent_point = 0x7f;
    place_opponent_in_queue(state);
  }
  previous = 0;
  for (; is_first || point < state->track_segment_limit; point += 2)
  {
    if (is_first || HEIGHT[point] >= 0)
    {
      s         = &state->sections[state->section_count];
      alternate = (state->segment_alternate_flag ^ point) & 2;
      flags     = state->segment_processed_flags[point * 2];
      if (!is_first || !state->scene.is_preview)
        bend_down(state, point);
      if (!is_first)
        add_edges(state, s, point, previous);
      is_first = 0;
      if (alternate && (flags & 0xc0) == 0x80)
        s->line[LEFT_POST] = s->line[RIGHT_POST] = NO_LINE;
      else
        add_posts(state, s, point);
      s->line[CROSS] =
          NEGATIVE(flags) ? NO_LINE : line_between(state, point + 1, point);
      s->segment  = state->current_segment_index;
      s->colour   = road_colour(state, alternate);
      s->flags    = flags;
      s->steering = state->segment_steering_flags;
      previous    = point;
      if (++state->section_count >= LAST_SECTION)
        return;
    }
    state->segment_processed_flags[point * 2] = 0x80;
    if (point >= state->scene.opponent_point)
    {
      state->scene.opponent_point = 0x7f;
      place_opponent_in_queue(state);
    }
    state->segment_depth_counter = LOW(state->segment_depth_counter + 1);
  }
}

/**
 * shiftCoordinateArrays: Keep the last points of a segment
 *
 * The last cross-section becomes the first of the next segment, which becomes
 * the current one.
 *
 * \param[out] previous Last left and right points.
 */
static void keep_last_points(scrstate_t *state, int *previous)
{
  int from; /* left point of the last cross-section */
  int i;    /* 1 for the right point */

  from = state->scene.last_point < 0 ? state->track_segment_limit - 2
                                     : state->scene.last_point;
  for (i = 0; i < 2; i++)
  {
    VIEW_X[i]          = VIEW_X[from + i];
    VIEW_Y[i]          = VIEW_Y[from + i];
    HEIGHT[i]          = HEIGHT[from + i];
    VIEW_X[GROUND + i] = VIEW_X[GROUND + from + i];
    VIEW_Y[GROUND + i] = VIEW_Y[GROUND + from + i];
    HEIGHT[GROUND + i] = HEIGHT[GROUND + from + i];
    previous[i]        = i;
  }
  advance_segment(state);
}

/* ----------------------------------------------------------------------- */

/**
 * generateTrackSegmentData: List the cross-sections for the distance
 *
 * Call it once for each track. A straight needs only those where the slope
 * changes. Each has a word with the segment and flags, then x, y and height
 * for its left and right points.
 */
void build_far_points(scrstate_t *state)
{
  int       i;         /* segment, then override, then cross-section */
  const u8 *overrides; /* segments with their own limit of the view */
  s16      *out;       /* place in the list */
  int       segment;   /* segment */
  int       visible;   /* walls that the next segment shows by bending */
  int       limit;     /* number of cross-sections */
  int       last;      /* last cross-section */
  int       flags; /* flags of the cross-section, then those and the segment */
  int       bend;  /* height above the line between its neighbours */
  int       side;  /* 1 for the right point */
  const u8 *p;     /* point in the track data */
  int       x;     /* x of the point */
  int       y;     /* y of the point */

  for (i = 0; i < (int)sizeof(state->render_depth); i++)
    state->render_depth[i] = 0x78;
  overrides = game_data + DEPTH_OVERRIDES + state->current_track_id * 8;
  for (i = 0; i < 4 && !NEGATIVE(overrides[i * 2]); i++)
    state->render_depth[overrides[i * 2]] = overrides[i * 2 + 1];

  out = state->far_points;
  for (segment = 0; segment < state->num_track_segments; segment++)
  {
    state->far_start[segment]    = out - state->far_points;
    state->current_segment_index = segment;
    advance_segment(state);
    load_segment_configuration(state, state->current_segment_index);
    visible = 0;
    if (NEGATIVE(state->segment_steering_flags))
      visible =
          state->track_direction_inversion_flag != state->reverse_direction_flag
              ? 0x8000
              : 0x4000;
    state->current_segment_index = segment;
    load_segment_configuration(state, segment);
    state->visibility_accumulator  = 0;
    state->track_height_difference = LOW(-state->segment_slope_flags);
    load_heights(state, 0, 0);
    limit = state->track_segment_limit >> 1;
    last  = state->max_segment_index >> 1;
    for (i = 0; i < limit; i++)
    {
      flags = state->segment_processed_flags[i * 4];
      if (NEGATIVE(flags))
        continue;
      state->segment_processed_flags[i * 4] = 0x80;
      if (i == 0)
        continue;
      if (i < last &&
          !(NEGATIVE(state->segment_processed_flags[last * 4]) &&
            i == last - 1) &&
          !NEGATIVE(state->segment_steering_flags) &&
          !(state->segment_geometry_indices[segment] == 0x25 && i == 6))
      {
        bend  = (HEIGHT[i * 2] & 0xffff) >> 1;
        bend -= ((HEIGHT[i * 2 - 2] + HEIGHT[i * 2 + 2]) & 0xffff) >> 2;
        if (absolute(W(bend)) < 0x50)
          continue;
      }
      flags = (flags & 0x3f) << 8 | segment;
      if (!NEGATIVE(state->segment_steering_flags))
        flags |= visible;
      *out++ = flags;
      for (side = 0; side < 2; side++)
      {
        p = edge_point(state, i * 2 + side);
        centre_transform(state, word_at(p), word_at(p + 2), &x, &y);
        *out++ = x;
        *out++ = y;
        *out++ = HEIGHT[i * 2 + side];
      }
    }
  }
  state->far_end = out - state->far_points;
}

/**
 * Place a distant point across the view
 *
 * Turns a point in a segment to the view's direction, at half the scale.
 *
 * \param[in] point Point.
 * \param[in] a     X in the segment.
 * \param[in] b     Y in the segment.
 */
static void place_far_x(scrstate_t *state, int point, int a, int b)
{
  int x; /* x relative to the camera */
  int y; /* y relative to the camera */

  switch (state->camera_rotation_flags)
  {
  case 0x00:
    x = a;
    y = b;
    break;
  case 0x40:
    x = SQUARE - b;
    y = a;
    break;
  case 0x80:
    x = SQUARE - a;
    y = SQUARE - b;
    break;
  default:
    x = b;
    y = SQUARE - a;
    break;
  }
  /* The base coordinates would overflow for the most distant squares. */
  x = (W(x) >> 1) + state->square_x * (SQUARE / 2) +
      (W(state->camera_grid_offset_x_high << 8 |
         LOW(state->base_coordinate_x)) >>
       1);
  y = (W(y) >> 1) + state->square_z * (SQUARE / 2) +
      (W(state->camera_grid_offset_z_high << 8 |
         LOW(state->base_coordinate_y)) >>
       1);
  place_x(state, point, W(x), W(y));
}

/**
 * transformCoordinates: List the distant sections
 *
 * Goes on from the current segment until the road leaves the view, then makes
 * the lines. Includes drawTrackLines.
 */
static void add_far_sections(scrstate_t *state)
{
  const s16 *in;        /* place in the list of distant cross-sections */
  int        last_x[2]; /* last x on the left and right edges */
  int        point;     /* point */
  u16        words
      [GROUND /
       2]; /* segment and flags of each cross-section, segmentRenderBuffer */
  int             side;  /* 1 for the right point */
  int             x;     /* x of the point */
  int             seen;  /* whether the wall below the point is seen */
  int             end;   /* point after the last */
  int             found; /* whether the opponent has been placed */
  road_section_t *s;     /* section */

  in = state->far_points + state->far_start[state->current_segment_index];
  last_x[0] = VIEW_X[LAST_X];
  last_x[1] = VIEW_X[LAST_X + 1];
  for (point = 2;;)
  {
    words[point >> 1]            = *in++;
    state->current_segment_index = LOW(words[point >> 1]);
    transform_segment(state, state->current_segment_index);
    for (side = 0; side < 2; side++, point++)
    {
      place_far_x(state, point, in[0], in[1]);
      HEIGHT[point]  = in[2];
      in            += 3;
      place_y(
          state, point, W(state->camera_height_baseline - HEIGHT[point]) >> 3);
      x    = VIEW_X[point];
      seen = side ? x > last_x[1] : x < last_x[0];
      if (x == last_x[side] && state->off_road_side_flags)
        seen = 1;
      if (words[point >> 1] & (side ? 0x4000 : 0x8000))
        seen = 1;
      last_x[side] = x;
      if (seen)
      {
        HEIGHT[GROUND + point] = GROUND_LEVEL;
        VIEW_X[GROUND + point] = x;
        place_y(state,
                GROUND + point,
                W(state->camera_height_baseline - GROUND_LEVEL) >> 3);
        roll_point(state, GROUND + point);
      }
      else
      {
        HEIGHT[GROUND + point] = NONE;
      }
      roll_point(state, point);
    }
    if (in >= state->far_points + state->far_end)
      in = state->far_points;

    /* Stop where the road leaves the view. */
    if (point * 2 >= state->render_depth[state->current_segment_index])
      break;
    if (!outcode_x(VIEW_X[point - 2]) || !outcode_x(VIEW_X[point - 1]))
      continue;
    side = HEIGHT[GROUND + point - 2] >= 0 ? 2 : 1;
    if (HEIGHT[GROUND + point - side] < 0 ||
        outcode_x(VIEW_X[GROUND + point - side]))
      break;
  }

  end   = point;
  found = 0;
  for (point  = 2; point < end && state->section_count < LAST_SECTION;
       point += 2)
  {
    s = &state->sections[state->section_count];
    add_edges(state, s, point, point - 2);
    add_posts(state, s, point);
    s->line[CROSS] = line_between(state, point + 1, point);
    s->segment     = LOW(words[point >> 1]);
    s->flags       = words[point >> 1] >> 8;
    state->section_count++;
    if (!found && s->segment == state->opponent_rear_segment)
    {
      place_opponent_in_queue(state);
      found = 1;
    }
  }
}

/**
 * processGameFrame: Make the lines of the road
 *
 * Lists the sections from near to far. This is the part of the original
 * routine from setupRendering as far as drawTrackLines.
 */
void build_scene(scrstate_t *state)
{
  int i;           /* line, then first point, then segment */
  int previous[2]; /* last left and right points, or -1 */

  state->line_end         = 0;
  state->section_count    = 1;
  state->opponent_section = -1;
  for (i = 0; i < LINES; i++)
    state->sections[0].line[i] = NO_LINE;
  state->sections[0].flags = 0;

  previous[0] = previous[1]    = -1;
  state->current_segment_index = state->player_segment_index;
  if (state->track_progression_offset < 0)
  {
    advance_segment(state);
    state->track_progression_offset = LOW(state->track_progression_offset);
  }
  if (!HIGH(state->track_progression_offset))
  {
    retreat_segment(state);
    if (state->current_segment_index == state->opponent_rear_segment)
      state->opponent_section = 0;
    advance_segment(state);
  }

  place_segment(state, 0, previous, 0);
  place_walls(state);
  add_near_lines(state);
  i = state->rendering_loop_index >> 1;
  if (i)
    state->segment_depth_counter =
        LOW(state->segment_depth_counter + (i >> 1) - 1);
  for (previous[0] = 0; previous[0] < i; previous[0] += 2)
    state->segment_processed_flags[previous[0] * 2] = 0x80;
  add_sections(state, i, 1);
  state->rendering_loop_index = 0;
  keep_last_points(state, previous);

  for (i = 0; i < 2; i++)
  {
    place_segment(state, 1, previous, i);
    place_walls(state);
    if (state->section_count < LAST_SECTION)
      add_sections(state, 2, 0);
    keep_last_points(state, previous);
  }

  state->far_section = state->section_count;
  add_far_sections(state);
  if (!NEGATIVE(state->selected_track_in_division))
    state->opponent_section = -1;
}

/**
 * renderTrackPreviewSegment: Make the lines of one segment
 *
 * Lists its sections from FIRST_PREVIEW_SECTION up, for the track preview.
 *
 * \param[in] segment Segment.
 */
void build_preview_segment(scrstate_t *state, int segment)
{
  int previous[2]; /* last left and right points, or -1 */
  int last;        /* left point of the last cross-section */

  state->current_segment_index  = segment;
  state->visibility_accumulator = 0;
  state->segment_depth_counter  = 0;
  state->rendering_loop_index   = 0;
  state->line_end               = 0;
  state->section_count          = FIRST_PREVIEW_SECTION;
  previous[0] = previous[1] = -1;
  state->scene.is_preview   = 1;
  place_segment(state, 0, previous, 0);
  last                              = state->max_segment_index;
  state->segment_processed_flags[0] = state->segment_processed_flags[last * 2] =
      0;
  add_sections(state, 0, 1);
  state->scene.is_preview = 0;
  state->far_section      = state->section_count;
  state->opponent_section = -1;

  /* Which side to draw first: the left, unless some cross-section is seen from
   * behind. */
  state->rendering_order_mode    = 0xe0;
  state->offset_from_road_center = -0x8000;
  if (VIEW_Y[0] > VIEW_Y[1] || VIEW_Y[8] > VIEW_Y[9] ||
      VIEW_Y[last] > VIEW_Y[last + 1])
    state->offset_from_road_center = 0;
}

/* ----------------------------------------------------------------------- */

#define OPPONENT_POINT 122 /* one for each opponentCorner */
#define BOX            128 /* quadVertexX4 */
#define BODY           132 /* lbW00D9B8, the lower part */
#define ROOF           136 /* quadVertexX0 */
#define SHADOW         140 /* lbW00D9C8 */

/**
 * Halve the distance between two values
 *
 * Limits the result to $FF either way.
 *
 * \param[in] from First value.
 * \param[in] to   Second value.
 *
 * \return         Half the distance.
 */
static int limited_half(int from, int to)
{
  int v; /* half the distance */

  v = W(to - from) >> 1;
  return v > 0xff ? 0xff : v < -0xff ? -0xff : v;
}

/**
 * calculateCoordinateDeltas: Measure an axle of the opponent's car
 *
 * Finds the middle of the axle and the vectors along it and up from it.
 *
 * \param[in] point Left point of the axle. The right one is 2 later.
 */
static void measure_axle(scrstate_t *state, int point)
{
  state->scene.xo =
      W(VIEW_X[point] + (W(VIEW_X[point + 2] - VIEW_X[point]) >> 1));
  state->scene.yo =
      W(VIEW_Y[point] + (W(VIEW_Y[point + 2] - VIEW_Y[point]) >> 1));
  state->scene.across_x = limited_half(VIEW_X[point], VIEW_X[point + 2]);
  state->scene.across_y = limited_half(VIEW_Y[point], VIEW_Y[point + 2]);
  state->scene.up_x     = state->scene.across_y >> 1;
  state->scene.up_y     = -state->scene.across_x >> 1;
}

/**
 * Place a point of the opponent's car
 *
 * Measures it from the middle of the axle.
 *
 * \param[in] point Point.
 * \param[in] x     X from the middle.
 * \param[in] y     Y from the middle.
 */
static void car_point(scrstate_t *state, int point, int x, int y)
{
  VIEW_X[point] = W(state->scene.xo + x);
  VIEW_Y[point] = W(state->scene.yo + y);
}

/**
 * Widen a box so that the sides meet
 *
 * The original puts these points a pixel further out.
 *
 * \param[in] point First point of the box.
 */
static void widen_box(scrstate_t *state, int point)
{
  VIEW_X[point + 2]++;
  VIEW_X[point + 3]++;
  VIEW_Y[point]++;
  VIEW_Y[point + 3]++;
}

/**
 * Make the lines round a box
 *
 * Joins each point to the next.
 *
 * \param[out] line  Place for the lines.
 * \param[in]  point First point of the box.
 *
 * \return           Place after the lines.
 */
static u32 *four_lines(scrstate_t *state, u32 *line, int point)
{
  int i; /* side */

  for (i = 0; i < 4; i++)
    *line++ = draw_line(state, point + i, point + ((i + 1) & 3), 0);
  return line;
}

/**
 * setupQuadVerticesWithOffset: Make the lines of a wheel
 *
 * This is a box half as wide as the axle from its middle to its end.
 *
 * \param[out] line Place for the lines.
 * \param[in]  x    X of a corner, from the middle of the axle.
 * \param[in]  y    Y of the corner.
 *
 * \return          Place after the lines.
 */
static u32 *add_wheel(scrstate_t *state, u32 *line, int x, int y)
{
  car_point(state, BOX, x - state->scene.up_x, y - state->scene.up_y);
  car_point(state, BOX + 1, x, y);
  car_point(state,
            BOX + 2,
            x + state->scene.across_x / 2,
            y + state->scene.across_y / 2);
  car_point(state,
            BOX + 3,
            x - state->scene.up_x + state->scene.across_x / 2,
            y - state->scene.up_y + state->scene.across_y / 2);
  widen_box(state, BOX);
  return four_lines(state, line, BOX);
}

/**
 * Make the lines of both wheels on an axle
 *
 * Call it after measure_axle.
 *
 * \param[out] line Place for the lines.
 */
static void add_wheels(scrstate_t *state, u32 *line)
{
  line = add_wheel(state, line, -state->scene.across_x, -state->scene.across_y);
  add_wheel(state,
            line,
            state->scene.across_x - state->scene.across_x / 2,
            state->scene.across_y - state->scene.across_y / 2);
}

/**
 * clampAndSetupCoordinates: Make the lines of the opponent's car
 *
 * Makes those of its shadow as well.
 */
void build_opponent(scrstate_t *state)
{
  static const u8 place[4] = {5, 8, 7, 10}, order[4] = {0, 2, 1, 3};
  int             slope;     /* half the slope of the ground across the car */
  int             shadow[4]; /* height of the shadow at each corner */
  int             i;         /* place in the order, then point of the shadow */
  int             k;         /* corner */
  int             point;     /* point of the corner */
  int             x;         /* half the width of a part, across */
  int             y;         /* half the width of a part, down */

  slope     = W(state->opponent_ground[1] - state->opponent_ground[0]) >> 1;
  shadow[0] = state->opponent_ground[0];
  shadow[1] = W(state->opponent_ground[2] - slope);
  shadow[2] = state->opponent_ground[1];
  shadow[3] = W(state->opponent_ground[2] + slope);
  for (i = 0; i < 4; i++)
  {
    k         = order[i];
    point     = OPPONENT_POINT + k;
    shadow[k] = W(shadow[k] + 0x50);
    if (state->opponent_corner[k] < shadow[k])
      shadow[k] = state->opponent_corner[k];
    place_x(state,
            point,
            state->track_coordinates_x[place[k]],
            state->track_coordinates_y[place[k]]);
    place_y(state,
            point,
            W(state->camera_height_baseline - state->opponent_corner[k]) >> 2);
    VIEW_X[SHADOW + k] = VIEW_X[point];
    place_y(
        state, SHADOW + k, W(state->camera_height_baseline - shadow[k]) >> 2);
    if (state->opponent_corner[k] >= 0)
      roll_point(state, point);
    if (shadow[k] >= 0)
      roll_point(state, SHADOW + k);
  }

  measure_axle(state, OPPONENT_POINT); /* the end nearer the camera */
  add_wheels(state, state->opponent_lines + 16);
  x = state->scene.across_x / 2;
  y = state->scene.across_y / 2;
  car_point(
      state, BODY, -x - state->scene.up_x / 2, -y - state->scene.up_y / 2);
  car_point(
      state, BODY + 3, x - state->scene.up_x / 2, y - state->scene.up_y / 2);
  x = state->scene.across_x / 4 + state->scene.across_x / 8;
  y = state->scene.across_y / 4 + state->scene.across_y / 8;
  car_point(state, BODY + 1, state->scene.up_x - x, state->scene.up_y - y);
  car_point(state, BODY + 2, state->scene.up_x + x, state->scene.up_y + y);
  widen_box(state, BODY);
  four_lines(state, state->opponent_lines + 4, BODY);
  for (i = SHADOW; i < SHADOW + 4; i += 2)
  {
    VIEW_X[i] = W(VIEW_X[i] - state->scene.up_x);
    VIEW_Y[i] = W(VIEW_Y[i] - state->scene.up_y + 1);
  }

  measure_axle(state, OPPONENT_POINT + 1);
  x = state->scene.across_x / 2;
  y = state->scene.across_y / 2;
  car_point(
      state, ROOF, -x - state->scene.up_x / 2, -y - state->scene.up_y / 2);
  car_point(state, ROOF + 1, -x, -y);
  car_point(state, ROOF + 2, x, y);
  car_point(
      state, ROOF + 3, x - state->scene.up_x / 2, y - state->scene.up_y / 2);
  widen_box(state, ROOF);
  four_lines(state, state->opponent_lines + 8, ROOF);
  state->opponent_lines[12] = draw_line(state, BODY, ROOF, 0);
  state->opponent_lines[13] = draw_line(state, BODY + 3, ROOF + 3, 0);
  state->opponent_lines[14] = draw_line(state, BODY + 1, ROOF + 1, 0);
  state->opponent_lines[15] = draw_line(state, BODY + 2, ROOF + 2, 0);
  add_wheels(state, state->opponent_lines + 24);
  for (i = SHADOW + 1; i < SHADOW + 4; i += 2)
  {
    VIEW_X[i] = W(VIEW_X[i] - state->scene.up_x);
    VIEW_Y[i] = W(VIEW_Y[i] - state->scene.up_y);
  }
  state->opponent_lines[32] = draw_line(state, SHADOW, SHADOW + 2, 0);
  state->opponent_lines[33] = draw_line(state, SHADOW, SHADOW + 1, 0);
  state->opponent_lines[34] = draw_line(state, SHADOW + 1, SHADOW + 3, 0);
  state->opponent_lines[35] = draw_line(state, SHADOW + 2, SHADOW + 3, 0);
}
