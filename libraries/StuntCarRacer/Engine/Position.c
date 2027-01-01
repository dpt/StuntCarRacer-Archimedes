/**
 * Position.c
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
 * Where the player's car is on the track.
 *
 * The map is 16 by 16 squares of $800 units. A road position is a distance
 * across the road (lateral) and along the segment (forward). The road is $180
 * wide, so its centre is at $C0.
 */

#include "StuntCarRacer/Engine/Physics.h"
#include "StuntCarRacer/Engine/Position.h"
#include "StuntCarRacer/Engine/State.h"
#include "StuntCarRacer/Engine/Track.h"

/* ----------------------------------------------------------------------- */

#define CURVE_ADJUSTMENTS 0x4dfb8 /* lbL04DFB8 */

#define SQUARE    0x800
#define MAP_SIZE  0x08000000u /* in the units of camera_world */
#define ROAD_HALF 0xc0
#define GROUND    0x1000

/**
 * calculateCameraTransform: Find the camera's place on the map
 *
 * Splits the position into squares and the place within a square, finds the
 * height of the car and the camera, then turns the map by quarter turns so
 * that the view is along +z, give or take 45 degrees. Includes
 * convertCameraToGridSpace.
 */
void calculate_camera_transform(scrstate_t *state)
{
  int v; /* value to split into high and low bytes */
  u32 x; /* place on the turned map */
  u32 z; /* place on the turned map */

  state->camera_rotation_flags = HIGH(state->camera_angle[Y] + 0x2000) & 0xc0;

  /* A position exactly on a boundary would belong to two squares. */
  if (!(state->camera_world[X] & 0xffff))
    state->camera_world[X]++;
  if (!(state->camera_world[Z] & 0xffff))
    state->camera_world[Z]++;
  v                          = state->camera_world[X] >> 15;
  state->sub_grid_offset_x   = LOW(v);
  state->track_view_offset_x = HIGH(v);
  v                          = state->camera_world[Z] >> 15;
  state->sub_grid_offset_z   = LOW(v);
  state->track_view_offset_y = HIGH(v);

  state->car_height_position = W(state->camera_world[Y] >> 11);
  v                          = state->average_wheel_velocity;
  v = (v & 0xffff) >= 0x500 ? v * 2 + 0x280 : v + 0x780;
  if (state->camera_angle[X] < 0)
    v -= state->camera_angle[X] >> 1;
  state->camera_height_baseline = W((W(v) >> 4) + state->car_height_position);

  /* Turn the map so that the view is along +z, give or take 45 degrees. */
  switch (state->camera_rotation_flags)
  {
  case 0x00:
    x = state->camera_world[X];
    z = state->camera_world[Z];
    break;
  case 0x40:
    x = MAP_SIZE - state->camera_world[Z];
    z = state->camera_world[X];
    break;
  case 0x80:
    x = MAP_SIZE - state->camera_world[X];
    z = MAP_SIZE - state->camera_world[Z];
    break;
  default:
    x = state->camera_world[Z];
    z = MAP_SIZE - state->camera_world[X];
    break;
  }
  v                                = -(int)(x >> 12 & (SQUARE - 1));
  state->camera_grid_offset_x_high = HIGH(v);
  state->base_coordinate_x = (state->base_coordinate_x & ~0xff) | LOW(v);
  v                        = -(int)(z >> 12 & (SQUARE - 1));
  state->camera_grid_offset_z_high = HIGH(v);
  state->base_coordinate_y = (state->base_coordinate_y & ~0xff) | LOW(v);
  state->camera_yaw_perspective_offset =
      ((state->camera_angle[Y] + 0x2000) & 0x3ffe) - 0x2000;
}

/**
 * transformSegmentToViewSpace: Place a segment in the view
 *
 * Finds the corner of the segment's square relative to the car, turned to suit
 * the view.
 *
 * \param[in] segment Segment.
 */
void transform_segment(scrstate_t *state, int segment)
{
  int x;    /* squares across from the car */
  int z;    /* squares away from the car */
  int swap; /* holds x during the exchange */

  x = (state->track_segment_coordinates[segment] & 0x0f) -
      state->track_view_offset_x;
  z = (state->track_segment_coordinates[segment] >> 4) -
      state->track_view_offset_y;
  if (state->camera_rotation_flags & 0x40)
  {
    swap = x;
    x    = z;
    z    = swap;
  }
  if (state->camera_rotation_flags == 0x40 ||
      state->camera_rotation_flags == 0x80)
    x = -x;
  if (state->camera_rotation_flags & 0x80)
    z = -z;
  state->square_x = (s8)x;
  state->square_z = (s8)z;
  state->base_coordinate_x =
      W((x * 8 + state->camera_grid_offset_x_high) * 256 |
        LOW(state->base_coordinate_x));
  state->base_coordinate_y =
      W((z * 8 + state->camera_grid_offset_z_high) * 256 |
        LOW(state->base_coordinate_y));
}

/**
 * applyTrackDirectionTransform: Turn to the segment's direction
 *
 * Finds the car's place in a segment from the corner of its square.
 *
 * \param[out] across Distance across the segment.
 * \param[out] along  Distance along the segment.
 */
static void direction_transform(scrstate_t *state, int *across, int *along)
{
  int x; /* corner of the square, across */
  int y; /* corner of the square, away */

  x = state->base_coordinate_x;
  y = state->base_coordinate_y;
  switch (state->track_height_difference)
  {
  case 0x00:
    *across = W(-x);
    *along  = W(-y);
    break;
  case 0x40:
    *across = W(-y);
    *along  = W(SQUARE + x);
    break;
  case 0x80:
    *across = W(SQUARE + x);
    *along  = W(SQUARE + y);
    break;
  default:
    *across = W(SQUARE + y);
    *along  = W(-x);
    break;
  }
}

/**
 * interpolateOpponentTrackPositionFromData: Place a point of a segment
 *
 * Turns a point in the current segment's track data to the view's direction.
 * The original has this code again in applyTrackDirectionTransform for the
 * centre of a curve.
 *
 * \param[in]  a First coordinate in the track data.
 * \param[in]  b Second coordinate in the track data.
 * \param[out] x Place across.
 * \param[out] y Place away.
 */
void centre_transform(scrstate_t *state, int a, int b, int *x, int *y)
{
  switch (state->track_height_difference)
  {
  case 0x00:
    *x = W(state->base_coordinate_x + a);
    *y = W(state->base_coordinate_y + b);
    break;
  case 0x40:
    *x = W(state->base_coordinate_x - b + SQUARE);
    *y = W(state->base_coordinate_y + a);
    break;
  case 0x80:
    *x = W(state->base_coordinate_x - a + SQUARE);
    *y = W(state->base_coordinate_y - b + SQUARE);
    break;
  default:
    *x = W(state->base_coordinate_x + b);
    *y = W(state->base_coordinate_y - a + SQUARE);
    break;
  }
}

/**
 * calculatePerspectiveAdjustment: Correct a distance from a centre
 *
 * Corrects the error in the result of magnitude(), by an amount that depends
 * on the curve.
 *
 * \param[in] x      Distance across.
 * \param[in] y      Distance away.
 * \param[in] radius Result of magnitude().
 *
 * \return           Corrected distance.
 */
static int adjust_radius(scrstate_t *state, int x, int y, int radius)
{
  u32 error; /* square of the distance, less that of the result */

  error = (u32)(x * x) + (u32)(y * y) - (u32)(radius * radius);
  return W(
      radius +
      (scale(W(error >> 8),
             game_data[CURVE_ADJUSTMENTS + state->track_geometry_type_index]
                 << 7) >>
       4));
}

/**
 * applyTrackSegmentGeometry: Find the car's place on the road
 *
 * Finds the road position and the direction of the road for the current
 * segment, which can be straight, diagonal or a curve. Near the end of some
 * curves it moves on to the next segment and starts again.
 */
static void apply_segment_geometry(scrstate_t *state)
{
  const u8 *p;         /* shape of the segment */
  int       slope;     /* direction of the segment */
  int       x;         /* car's place across, from the corner or the centre */
  int       y;         /* car's place away, from the corner or the centre */
  polar_t   direction; /* direction from the centre of the curve */
  int       radius;    /* distance from the centre of the curve */
  int       angle;     /* direction on the map */
  int       along;     /* distance along the curve */
  int       shift;     /* places to shift it right */
  int       saved;     /* segment to go back to */

  for (;;)
  {
    load_segment_configuration(state, state->current_segment_index);
    p = geometry(state->geometry_database_offset);
    transform_segment(state, state->current_segment_index);
    state->track_height_difference =
        LOW(state->camera_rotation_flags - state->segment_slope_flags);
    slope = state->segment_slope_flags << 8;

    if (!NEGATIVE(state->segment_steering_flags))
    {
      direction_transform(state, &x, &y);
      if (state->segment_steering_flags & 0x40)
      { /* diagonal */
        state->lateral_road_position =
            W(scale(W(x - y), 0xb5 << 7) - word_at(p + 2));
        state->forward_road_position = scale(W(x + y), p[7] << 7);
        state->segment_target_angle  = W(word_at(p + 4) + slope);
      }
      else
      {
        state->lateral_road_position = W(x - word_at(p + 2));
        state->forward_road_position = y;
        state->segment_target_angle  = W(slope);
      }
      return;
    }

    centre_transform(state, word_at(p + 2), word_at(p + 4), &x, &y);
    direction = angle_of(x, y);
    radius    = magnitude(x, y, direction.ratio);
    angle     = direction.angle + (state->camera_rotation_flags << 8) + 0x8000;
    state->segment_target_angle =
        W(angle + 0x4000 - (state->track_direction_inversion_flag << 8));

    along = scale(absolute(W(angle - word_at(p + 6) * 64 - slope)), p[8] << 7);
    shift = 1 - (state->segment_steering_flags & 3);
    along = shift < 0 ? along << -shift : (along & 0xffff) >> shift;
    state->forward_road_position = W(along);
    if ((s8)(((along & 0xffff) >> 7) + 2) < (s8)state->track_segment_limit)
      break;
    if (state->track_geometry_type_index != 1 &&
        state->track_geometry_type_index != 3)
      break;
    saved = state->current_segment_index;
    if (state->reverse_direction_flag)
      retreat_segment(state);
    else
      advance_segment(state);
    if ((state->track_segment_properties_table[state->current_segment_index] &
         0x0f) != 4)
    {
      state->current_segment_index = saved;
      break;
    }
  }
  state->lateral_road_position =
      W(word_at(p + 9) - adjust_radius(state, x, y, radius));
  if (state->track_direction_inversion_flag)
    state->lateral_road_position = W(-state->lateral_road_position);
}

/**
 * Check whether the car is off the road
 *
 * Finds the distance from the centre of the road. Further than $100 from it
 * the car is off the track, which starts the timer for putting it back.
 */
static void check_road_boundaries(scrstate_t *state)
{
  int offset;   /* distance from the centre, with its side */
  int distance; /* distance from the centre */
  int i;        /* particle */

  offset = W(state->lateral_road_position - ROAD_HALF);
  if (state->reverse_direction_flag)
    offset = W(-offset);
  state->offset_from_road_center = offset;
  distance                       = absolute(offset);
  state->off_road_side_flags     = distance < ROAD_HALF ? 0
                                   : offset < 0         ? 0x80
                                                        : 0x02;

  if (distance >= 0x100)
  {
    if (NEGATIVE(state->off_track_state_flags))
      return;
    state->off_track_state_flags   = 0x80;
    state->track_side_indicator    = HIGH(offset);
    state->restart_timer_countdown = 0x10 * FRAMERATE_MULTIPLIER;
    for (i = 0; i < 32; i++)
      state->debris_particle_y_positions[i] = 0xd4;
  }
  else if (!(state->off_track_state_flags & 0x40))
  {
    state->off_track_state_flags      = 0;
    state->race_completion_check_flag = 0;
  }
}

/**
 * getSegmentAtGridCoordinate: Find the segment under the car
 *
 * Looks on the car's square, then on the square beyond its nearest edge.
 * Includes findSegmentBySubGridAdjustment.
 *
 * \return Segment, or $FF if there is none.
 */
static int find_segment(scrstate_t *state)
{
  int square;  /* square of the map, $zx */
  int segment; /* segment on the car's square */
  int x;       /* place in the square, across */
  int z;       /* place in the square, away */

  if (state->track_view_offset_x >= 16 || state->track_view_offset_y >= 16)
    return 0xff;
  square  = state->track_view_offset_y << 4 | state->track_view_offset_x;
  segment = state->track_segment_grid[square];
  if (segment != 0xff)
    return segment;

  x = state->sub_grid_offset_x;
  z = state->sub_grid_offset_z;
  if (z < x && x + z >= 0x100)
  {
    if (state->track_view_offset_x == 15)
      return 0xff;
    square++;
  }
  else if (z < x)
  {
    if (state->track_view_offset_y == 0)
      return 0xff;
    square -= 0x10;
  }
  else if (x + z >= 0x100)
  {
    if (state->track_view_offset_y == 15)
      return 0xff;
    square += 0x10;
  }
  else
  {
    if (state->track_view_offset_x == 0)
      return 0xff;
    square--;
  }
  return state->track_segment_grid[square];
}

/**
 * calculateTrackPosition: Find the progress along the segment
 *
 * Measures in the direction of the race, then finds which cross-section the
 * drawing starts from.
 */
static void calculate_track_position(scrstate_t *state)
{
  int length; /* length of the segment */
  int v;      /* distance along the segment */

  length = W(state->track_mode_parameter << 8);
  v      = state->forward_road_position;
  if (state->reverse_direction_flag)
    v = W(length - v);
  state->track_progression_byte   = v;
  v                               = W(v + 0x40);
  state->track_progression_offset = v;
  if (v >= length)
  {
    state->track_progression_offset = W(0x8000 | LOW(v));
    v                               = 0;
  }
  state->rendering_loop_index = LOW((HIGH(v) + 1) * 4);
  v                           = 0x20 - HIGH(state->track_progression_byte);
  if (state->track_progression_offset < 0)
    v += state->track_mode_parameter;
  state->segment_depth_counter = state->visibility_accumulator = LOW(v);
}

/**
 * processGameFrame: Find the player's car on the track
 *
 * Finds the segment, the place on it and the progress. If the car is off the
 * map, uses the progress from the last time. This is the part of the original
 * routine before the opponent moves.
 *
 * \return 1, or 0 if the car is off the map.
 */
int locate_player(scrstate_t *state)
{
  int segment; /* segment under the car */

  segment = find_segment(state);
  if (segment == 0xff)
  {
    state->off_track_state_flags = 0xc0;
    state->track_progression_offset =
        W(state->prev_track_progression_offset << 8 |
          LOW(state->track_progression_offset));
    state->visibility_accumulator = state->prev_visibility_accumulator;
    state->segment_depth_counter  = state->prev_segment_depth_counter;
    return 0;
  }
  state->current_segment_index = segment;
  apply_segment_geometry(state);
  check_road_boundaries(state);
  state->player_segment_index = state->current_segment_index;
  if (!(state->off_track_state_flags & 0x40))
    state->last_valid_segment_index = state->current_segment_index;
  calculate_track_position(state);
  state->prev_track_progression_offset = HIGH(state->track_progression_offset);
  state->prev_visibility_accumulator   = state->visibility_accumulator;
  state->prev_segment_depth_counter    = state->segment_depth_counter;
  return 1;
}

/**
 * Check whether the car can be put on a segment
 *
 * Bends and the segments in the track's own list are not suitable.
 *
 * \param[in] segment Segment to check.
 *
 * \return            1 if it is suitable, or 0.
 */
static int can_start_on(scrstate_t *state, int segment)
{
  int i; /* entry in the list */

  if (NEGATIVE(
          game_data[GEOMETRY_TYPES +
                    (state->track_segment_properties_table[segment] & 0x0f)]))
    return 0;
  for (i = 0; i < state->track_feature_count; i++)
    if (state->track_feature_data[i] == segment)
      return 0;
  return 1;
}

/**
 * applyCameraLateralOffset: Move the car to one side of the road
 *
 * Starts on the side that the car left the track from.
 */
static void offset_sideways(scrstate_t *state)
{
  int side; /* distance to move, with its side */

  side = NEGATIVE(state->track_side_indicator) ? -(0xa0 << 7) : 0xa0 << 7;
  state->camera_world[Z] += scale(W(-state->matrix[2]), side) * 64;
  state->camera_world[X] += scale(state->matrix[3], side) * 64;
}

/**
 * Clear the variables of the car
 *
 * Clears the same range of variables as the original, from rotatedCameraX up
 * to opponentFrontWheelAccel.
 */
static void clear_car(scrstate_t *state)
{
  int i; /* index of the entry to clear */

#define CLEAR(kind, name, offset, count)                                       \
  if (offset >= 0x0d5cc && offset < 0x0d65e)                                   \
    for (i = 0; i < count; i++)                                                \
      ((int *)&state->name)[i] = 0;
  STATE(CLEAR)
}

/**
 * initializePlayerAtSegment: Put the car above the road
 *
 * Finds a suitable segment, at or before the one given, then hangs the car
 * above it, ready to be lowered.
 *
 * \param[in] segment Segment to put it above.
 */
void place_player(scrstate_t *state, int segment)
{
  int square; /* square of the map, $zx */
  int turn;   /* eighth of a turn for a diagonal segment */
  int i;      /* wheel */

  state->current_segment_index = segment;
  while (!can_start_on(state, state->current_segment_index))
    retreat_segment(state);
  state->player_segment_index = state->current_segment_index;
  clear_car(state);
  state->race_start_timer = 0xf0;
  load_segment_configuration(state, state->current_segment_index);
  square = state->track_segment_coordinates[state->current_segment_index];
  state->camera_world[X] = ((square & 0x0f) * 0x80 + 0x40) << 16;
  state->camera_world[Z] = ((square >> 4) * 0x80 + 0x40) << 16;
  state->camera_world[Y] = 0x04000000;
  turn                   = state->track_geometry_type_index == 4 ||
                                   state->track_geometry_type_index == 10
                               ? 0x20
                               : 0;
  state->camera_angle[Y] =
      W(((state->segment_slope_flags ^ state->reverse_direction_flag) + turn)
        << 8);

  calculate_camera_transform(state);
  apply_segment_geometry(state);
  check_road_boundaries(state);
  update_game_physics(state);

  state->camera_world[Y] = 0x00100000;
  if (state->race_start_complete)
  {
    state->camera_world[Y]  = state->wheel_height[REAR] * 512 + 0x00180000;
    state->race_start_timer = 0xe6;
  }
  state->track_surface_height = W(state->wheel_height[REAR] >> 2);
  offset_sideways(state);
  for (i = 0; i < 3; i++)
  {
    state->wheel_height[i] = state->track_surface[i] = GROUND;
    state->previous_suspension[i]                    = 0;
  }
  calculate_camera_transform(state);
  state->chain_vertical_position = 0xb0;
  state->chain_lift_velocity     = 8 / FRAMERATE_MULTIPLIER;
}
