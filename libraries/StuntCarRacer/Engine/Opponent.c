/**
 * Opponent.c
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
 * The opponent's car: how it drives, its springs, its place on the track and
 * collisions with the player.
 *
 * Its wheels are in the order front left, front right, rear, as the player's.
 *
 * The two-computer game is left out.
 */

#include "StuntCarRacer/Engine/Opponent.h"
#include "StuntCarRacer/Engine/Physics.h"
#include "StuntCarRacer/Engine/Position.h"
#include "StuntCarRacer/Engine/State.h"
#include "StuntCarRacer/Engine/Track.h"

/* ----------------------------------------------------------------------- */

/* Offsets in the game data. */
#define TRAITS 0x1068a /* opponentBehaviorTraits */
#define DISTANCE_LOOKUP                                                        \
  0x1084a /* distanceLookupTable: half of the car's width when it leans */
#define MOVEMENT_PATTERNS 0x4d734 /* aiMovementPatterns */
#define DAMPING           0x55bea /* opponentSuspensionDampingTable */

/* opponentBehaviorTraits */
#define FOLLOWS    0x02
#define HOPS       0x04
#define AGGRESSIVE 0x08
#define BLOCKS     0x20

#define LEFT_SIDE  0x20 /* places to aim for on the road */
#define RIGHT_SIDE 0xe0
#define LOWEST     (-0x60)

/**
 * Check how the opponent behaves
 *
 * Looks in the table of traits for the current opponent.
 *
 * \param[in] trait FOLLOWS, HOPS, AGGRESSIVE or BLOCKS.
 *
 * \return          Non-zero if the opponent has the trait.
 */
static int has_trait(scrstate_t *state, int trait)
{
  int driver; /* whose traits to use */

  /* With several players, opponents 0 and 1 stand for two of the drivers. */
  driver = state->additional_player_count
               ? state->driver_cars[state->opponent_id & 1]
               : state->opponent_id;

  return game_data[TRAITS + driver] & trait;
}

/* ----------------------------------------------------------------------- */

/**
 * averageWheelVelocities: Average the velocities of two wheels
 *
 * Gives both wheels the average.
 *
 * \param[in] a First wheel.
 * \param[in] b Second wheel.
 */
static void share_velocity(scrstate_t *state, int a, int b)
{
  state->opponent_wheel_velocity[a] = state->opponent_wheel_velocity[b] =
      W(state->opponent_wheel_velocity[a] +
        state->opponent_wheel_velocity[b]) >>
      1;
}

/**
 * updateOpponentWheelSuspension: Limit the lean between two wheels
 *
 * Keeps two wheels within a height of each other by moving the higher one down
 * and sharing the velocities. When the rear wheel is one of them, also changes
 * the velocities of a car in the air.
 *
 * \param[in] limit Greatest difference in height.
 * \param[in] a     First wheel.
 * \param[in] b     Second wheel.
 *
 * \return          Difference in height before that.
 */
static int limit_lean(scrstate_t *state, int limit, int a, int b)
{
  int       difference; /* height of a above b */
  int       excess;     /* height to take off, if negative */
  int       i;          /* wheel */
  const u8 *p;          /* entry in the table of changes in velocity */

  difference =
      W(state->opponent_wheel_position[a] - state->opponent_wheel_position[b]);
  excess = W(limit - absolute(difference));
  if (excess < 0)
  {
    i = difference < 0 ? b : a;
    state->opponent_wheel_position[i] =
        W(state->opponent_wheel_position[i] + excess);
    share_velocity(state, FRONT_LEFT, FRONT_RIGHT);
    if (b != REAR)
      return difference;
    share_velocity(state, REAR, FRONT_RIGHT);
    share_velocity(state, FRONT_LEFT, FRONT_RIGHT);
  }
  if (b != REAR || state->ai_enabled)
    return difference;
  if (W(state->opponent_wheel_velocity[a] -
        state->opponent_wheel_velocity[REAR]) >= 0x10)
    return difference;
  p = game_data + DAMPING;
  for (i = 0; i < 3; i++)
    state->opponent_wheel_velocity[i] =
        W(state->opponent_wheel_velocity[i] + (p[i * 2] << 8 | p[i * 2 + 1]));
  return difference;
}

/**
 * convertOpponentWheelsToCarFootprint: Find the corners of the car
 *
 * The rear has one spring but two corners, which lean as the front does.
 */
static void find_corners(scrstate_t *state)
{
  int left;  /* height of the front left wheel */
  int right; /* height of the front right wheel */
  int rear;  /* height of the middle of the rear */
  int half;  /* half of the lean */

  left  = W(state->opponent_wheel_position[FRONT_LEFT] + 0x50);
  right = W(state->opponent_wheel_position[FRONT_RIGHT] + 0x50);
  rear  = W(state->opponent_wheel_position[REAR] + 0x50);
  half  = W(right - left) >> 1;
  state->opponent_corner[0] = left;
  state->opponent_corner[1] = W(rear - half);
  state->opponent_corner[2] = right;
  state->opponent_corner[3] = W(rear + half);
}

/**
 * calculateOpponentWheelForces: Move the opponent's springs
 *
 * Finds the force of each spring from how far it is pressed and how fast, then
 * moves the wheels. Some opponents hop now and then.
 */
static void update_springs(scrstate_t *state)
{
  int clearance; /* height of the car when it is at rest */
  int touching;  /* non-zero if any wheel is on the ground */
  int sum;       /* sum of the forces */
  int i;         /* wheel */
  int height;    /* how far the spring is pressed */
  int v;         /* force of the spring, then lean of the front */

  clearance = NEGATIVE(state->segment_steering_flags) ? 0x7c : 0x28;
  state->min_boundary_distance = -0x8000;
  touching = sum = 0;
  for (i = 0; i < 3; i++)
  {
    height = W(state->opponent_ground[i] - state->opponent_wheel_position[i]);
    if (height >= state->min_boundary_distance)
      state->min_boundary_distance = height;
    height = W(height + clearance);
    if (height < LOWEST)
      height = LOWEST;
    v = W(height - state->opponent_wheel_height[i]);
    v = W((v * (0x114 * FRAMERATE_MULTIPLIER) >> 8) + height);
    if (v < 0)
      v = 0;
    if (v > 0x3ff)
      v = 0x3ff;
    touching                              |= v;
    state->opponent_wheel_acceleration[i]  = v - clearance;
    state->opponent_wheel_height[i]        = height;
    sum                                   += v - clearance;
  }
  state->ai_enabled = LOW(touching >> 8 | touching);
  for (i = 0; i < 3; i++)
    state->opponent_wheel_force[i] =
        (sum + state->opponent_wheel_acceleration[i] * 5) >> 3;

  if (has_trait(state, HOPS) &&
      !((state->opponent_wheel_velocity[REAR] |
         state->opponent_wheel_force[REAR]) &
        0xfffc) &&
      !(next_random(&state->random) & 0x0f))
    state->opponent_wheel_velocity[REAR] = 0xa0;

  for (i = 0; i < 3; i++)
  {
    state->opponent_wheel_velocity[i] =
        W(state->opponent_wheel_velocity[i] +
          per_step(state->opponent_wheel_force[i]));
    state->opponent_wheel_position[i] =
        W(state->opponent_wheel_position[i] +
          (per_step(state->opponent_wheel_velocity[i]) >> 1));
  }
  v = limit_lean(state, 0x128, FRONT_LEFT, FRONT_RIGHT);
  limit_lean(state, 0x170, v < 0 ? FRONT_RIGHT : FRONT_LEFT, REAR);
  find_corners(state);
}

/* ----------------------------------------------------------------------- */

/**
 * processOpponentAI: Choose whether to swerve
 *
 * Swerves now and then when the player is behind, on the first straight
 * segment after a bend, if there is no obstacle. A swerve follows one of two
 * patterns, one step for each tick of the clock.
 */
static void plan_movement(scrstate_t *state)
{
  const s8 *pattern; /* pattern of the swerve */
  int       timer;   /* steps of the swerve left */
  int       i;       /* place in the pattern */

  if (!state->ai_enabled)
    return;
  pattern                         = (const s8 *)game_data + MOVEMENT_PATTERNS;
  state->opponent_segment_offset1 = state->opponent_segment_offset2 =
      state->ai_movement_override = 0;
  timer                           = state->ai_action_timer;
  if (timer)
  {
    if (!NEGATIVE(state->frame_throttle_flag))
      state->ai_action_timer--;
    i = (timer + state->ai_pattern_offset) & 15;
    if (pattern[i] >= 0)
      state->opponent_segment_offset1 = pattern[i];
    else
      state->opponent_segment_offset2 = LOW(-pattern[i]);
    state->ai_movement_override = LOW(pattern[(i + 5) & 15]);
  }
  else if (!NEGATIVE(
               state->segment_visibility_data[state->opponent_segment_index]) &&
           !NEGATIVE(state->opponent_ahead_flag) &&
           !NEGATIVE(state->segment_steering_flags) &&
           NEGATIVE(state->ai_pattern_control_flags))
  {
    state->ai_pattern_offset =
        state->ai_pattern_control_flags & 0x40 ? 0x10 : 0x08;
    if (state->opponent_id >= (next_random(&state->random) & 0x1f))
      state->ai_action_timer = 0x10;
  }
  state->ai_pattern_control_flags =
      state->reverse_direction_flag >> 1 ^ state->segment_steering_flags;
}

/**
 * setAITargetSpeed: Set the opponent's engine force
 *
 * Uses the force for the league, or less during a swerve. The target is an
 * acceleration by the time it is used.
 */
static void set_target_speed(scrstate_t *state)
{
  int high; /* low byte, as the original has it */

  high = LOW(state->ai_base_speed_high - (state->ai_action_timer ? 0x19 : 0));
  state->ai_target_speed =
      state->ai_enabled ? W(state->ai_base_speed_low << 8 | high) : 0;
}

/**
 * applyOpponentCollisionAvoidance: Keep to the speed limit
 *
 * Brakes when the opponent is faster than the limit of its segment, and pulls
 * harder when it is slower.
 */
static void obey_limit(scrstate_t *state)
{
  int limit;  /* speed limit of the segment */
  int excess; /* speed over the limit */

  if (!state->ai_enabled)
    return;
  limit = state->segment_visibility_data[state->opponent_segment_index];
  if (!NEGATIVE(limit) && limit >= state->ai_look_ahead_distance)
    limit = state->ai_look_ahead_distance;
  excess = HIGH(state->ai_current_speed) - (limit & 0x7f);
  if (excess >= 0)
    state->boundary_collision_direction_flag = 0x80;
  if (excess == 0)
    return;
  if (excess > 0)
  {
    state->ai_target_speed = W(-state->ai_target_speed);
    if (excess < 0x0e)
      return;
  }
  excess = LOW(excess);
  if (!NEGATIVE(
          state->segment_visibility_data[state->opponent_segment_index]) &&
      NEGATIVE(excess) && state->boundary_collision_direction_flag)
  {
    if (excess >= 0xfe)
      return;
    state->boundary_collision_direction_flag &= 0x7f;
  }
  state->ai_target_speed = W(state->ai_target_speed * 2);
}

/**
 * updateOpponentAcceleration: Change the opponent's speed
 *
 * Takes drag from the force, with less of it when close behind the player,
 * then adds the effect of the slope.
 */
static void accelerate(scrstate_t *state)
{
  int drag;  /* drag, then effect of the slope */
  int speed; /* high byte of the speed */
  int v;     /* acceleration */
  int slope; /* ground at the front, less that at the rear */

  drag  = 0;
  speed = HIGH(state->ai_current_speed);
  if (!NEGATIVE(speed))
  {
    v = LOW(state->ai_current_speed >> 7);
    if (NEGATIVE(state->drafting_timer) && NEGATIVE(state->opponent_ahead_flag))
      v = v < 0x14 ? 0 : v - 0x14;
    drag = v * speed >> 6;
    if (state->ai_enabled && state->ai_target_speed >= 0)
    {
      v = state->ai_target_speed - speed;
      if (NEGATIVE(state->segment_steering_flags))
        v -= speed + 0x23;
      state->ai_target_speed = W(v);
    }
  }
  v = state->ai_target_speed - drag;
  if (state->ai_enabled)
  {
    slope = W((((state->opponent_ground[FRONT_LEFT] +
                 state->opponent_ground[FRONT_RIGHT]) &
                0xffff) >>
               1) -
              state->opponent_ground[REAR]);
    drag  = (slope < 0 ? -slope : slope);
    if (drag >= 0x200)
      drag = 0x1fe;
    drag >>= 1;
    drag  += drag >> 2;
    v     += slope < 0 ? -drag : drag;
  }
  state->ai_current_speed = W(state->ai_current_speed + per_step(W(v)));
  if (state->ai_current_speed < 0)
    state->ai_current_speed = 0;
}

/**
 * processOpponentLogic: Drive the opponent
 *
 * Runs the springs and the driving, then moves the opponent along the track.
 * It waits until the player has started, and stops after a crash.
 */
static void drive(scrstate_t *state)
{
  int v; /* distance to move, then place on the segment */

  if (!state->race_start_complete || state->crash_recovery_timer)
    return;
  load_segment_configuration(state, state->opponent_segment_index);
  update_springs(state);
  plan_movement(state);
  set_target_speed(state);
  obey_limit(state);
  accelerate(state);

  v = W(per_step(scale(state->ai_current_speed,
                       state->segment_orientation_alternate << 7))) *
          8 +
      state->opponent_speed_fractional;
  state->opponent_speed_fractional = LOW(v);
  v = W(state->opponent_sub_segment_progress + (v >> 8));
  if (HIGH(v) >= state->track_mode_parameter)
  {
    v = W(v - (state->track_mode_parameter << 8));
    if (++state->opponent_segment_index >= state->num_track_segments)
      state->opponent_segment_index = 0;
  }
  state->opponent_sub_segment_progress = v;
}

/* ----------------------------------------------------------------------- */

/**
 * calculatePlayerDistance: Measure the distance between the cars
 *
 * Measures along the track, the shorter way round it, and finds which car is
 * ahead. In spite of its name, opponent_ahead_flag is set when the opponent is
 * behind.
 */
static void measure_distance(scrstate_t *state)
{
  int v;        /* distance from the player to the opponent */
  int distance; /* the same without its sign */

  v = W(
      W(state->opponent_sub_segment_progress - state->track_progression_byte) >>
      3);
  v = W(v + state->segment_world_positions[state->opponent_segment_index] -
        state->segment_world_positions[state->player_segment_index]);
  state->player_distance_difference = v;
  distance                          = absolute(v) & 0xffff;
  v = (state->start_world_position - distance) & 0xffff;
  if (v >= distance)
    v = distance;
  state->opponent_distance = v;
  v = state->player_distance_difference ^ (v == distance ? 0 : 0x8000);
  state->opponent_ahead_flag = HIGH(v);
}

/**
 * calculateOpponentCollisionForces: Collide with the player
 *
 * Pushes the player's car up or down, sideways and along the track, and adds
 * to the damage. Does nothing if a car is in the air and they are far enough
 * apart in height.
 *
 * \param[in] across       Distance between the cars across the road.
 * \param[in] player_right Non-zero if the player is on the right.
 */
static void collide(scrstate_t *state, int across, int player_right)
{
  int height; /* height of the player above the opponent */
  int v;      /* difference in height or speed, then damage */
  int i;      /* wheel */

  if (!state->race_start_complete)
    return;
  if (!state->ai_enabled || !state->wheel_movement_active)
  {
    height = W(state->car_height_position -
               state->opponent_wheel_position[FRONT_LEFT]);
    v      = absolute(W(height + 0x28));
    if (v >= 0xc0)
    {
      state->opponent_collision_timer = 3 * FRAMERATE_MULTIPLIER;
      return;
    }
    if (state->opponent_collision_timer)
    {
      state->opponent_collision_timer--;
      v                                        = 0x100 - v;
      state->vertical_opponent_collision_force = W((height < 0 ? -v : v) * 16);
    }
  }
  if (across < 0x2d && LOW(state->opponent_distance) < 8)
    state->lateral_opponent_collision_force =
        W((player_right ? 0x0800 : 0xf800) |
          LOW(state->lateral_opponent_collision_force));
  if (!NEGATIVE(state->opponent_collision_active))
  {
    v = W((state->crash_recovery_timer ? 0 : state->ai_current_speed) -
          state->car_local_velocity[Z]);
    state->forward_opponent_collision_force = (v >> 1) + (v < 0 ? -3 : 3);
  }
  state->collision_active_flag     = 0x80;
  state->opponent_collision_active = 0x80;
  if (NEGATIVE(state->frame_throttle_flag))
    return;
  v = 0x200 + absolute(state->lateral_opponent_collision_force) +
      absolute(state->vertical_opponent_collision_force) +
      absolute(state->forward_opponent_collision_force);
  for (i = 0; i < 3; i++)
  {
    state->accumulated_force[i] += HIGH(v);
    if (state->accumulated_force[i] > 0xff)
      state->accumulated_force[i] = 0xff;
  }
  state->damage_accumulation_active = 0x80;
}

/**
 * adjustOpponentPositionStandard: Pass the player
 *
 * Aims for the side with more room if the cars are in line.
 *
 * \param[in] across       Distance between the cars across the road.
 * \param[in] player_right Non-zero if the player is on the right.
 */
static void pass_player(scrstate_t *state, int across, int player_right)
{
  if (across >= 0x38)
    return;
  if (player_right)
    state->opponent_target_lateral_position =
        state->player_lateral_position < 0x60 ? RIGHT_SIDE : LEFT_SIDE;
  else
    state->opponent_target_lateral_position =
        state->player_lateral_position >= 0xa0 ? LEFT_SIDE : RIGHT_SIDE;
}

/**
 * handleOpponentPositioning: Choose where to aim on the road
 *
 * Chooses by the distance to the player and the opponent's traits, but keeps
 * to the middle of the road for a bend. Collides if the cars touch. This is
 * the first part of the original routine.
 */
static void choose_position(scrstate_t *state)
{
  int across;       /* distance between the cars across the road */
  int player_right; /* whether the player is on the right */
  int distance;     /* distance between the cars along the track */
  int behind;       /* whether the opponent is behind */
  int i;            /* place for an opponent on its own, then segment */

  state->drafting_timer                   = 0;
  state->opponent_target_lateral_position = state->opponent_lateral_position;
  across = state->opponent_lateral_position - state->player_lateral_position;
  player_right = across < 0;
  if (player_right)
    across = -across;
  distance = state->opponent_distance;
  behind   = NEGATIVE(state->opponent_ahead_flag);

  if (distance < 0x100)
  {
    if (distance < 0x40 && (behind || across < 0x32))
      state->drafting_timer = 0xff;
    if (distance < 0x10 && across < 0x32 &&
        (state->lateral_road_position & 0xffff) < 0x180)
    {
      collide(state, across, player_right);
    }
    else
    {
      state->opponent_collision_timer  = 0;
      state->opponent_collision_active = 0;
    }
    if (distance < 0x18)
    {
      if (!has_trait(state, AGGRESSIVE) || behind || distance < 0x0e)
      {
        if (across < 0x38)
          state->opponent_target_lateral_position =
              player_right ? LEFT_SIDE : RIGHT_SIDE;
        return;
      }
      distance = 0x100;
    }
    else if (behind)
    {
      pass_player(state, across, player_right);
      return;
    }
    else if (distance < 0x32)
    {
      if (has_trait(state, FOLLOWS))
        state->opponent_target_lateral_position =
            state->player_lateral_position;
      else
        pass_player(state, across, player_right);
    }
    else if (distance < 0xc8 && has_trait(state, BLOCKS))
    {
      pass_player(state, across, player_right);
    }
    else
    {
      distance = 0x100;
    }
  }
  if (distance >= 0x100)
  {
    i = has_trait(state, AGGRESSIVE) ? 0x6e : 0x40;
    state->opponent_target_lateral_position =
        state->opponent_id & 1 ? LOW(~i) : i;
  }

  /* Keep to the middle of the road for a bend. */
  state->current_segment_index = state->opponent_segment_index;
  for (i = 0; i < 2; i++)
  {
    if (NEGATIVE(
            game_data[GEOMETRY_TYPES + (state->track_segment_properties_table
                                            [state->current_segment_index] &
                                        0x0f)]))
      state->opponent_target_lateral_position = 0x80;
    advance_segment(state);
  }
}

/**
 * handleOpponentPositioning: Steer the opponent
 *
 * Moves one step towards the chosen place, unless it is close enough, or
 * follows a swerve. This is the rest of the original routine.
 */
static void steer(scrstate_t *state)
{
  int v;     /* distance to the place, then new place */
  int right; /* whether to go right */

  v     = state->ai_movement_override;
  right = !NEGATIVE(v);
  if (!v)
  {
    v     = state->opponent_target_lateral_position -
            state->opponent_lateral_position;
    right = v > 0;
    v     = LOW(v);
  }
  if (right ? v < 0x10 : v >= 0xf0 || v == 0)
    return;
  v = state->opponent_lateral_position + (right ? 1 : -1);
  if (state->ai_enabled && v >= 0x20 && v < 0xe1)
    state->opponent_lateral_position = v;
}

/* ----------------------------------------------------------------------- */

/**
 * calculateTrackCoordinateBehindOpponent: Find a place behind it
 *
 * Finds the segment and the distance along it of a place behind the opponent,
 * and makes that segment the current one.
 *
 * \param[in] distance Distance behind the opponent.
 *
 * \return             Distance along the segment.
 */
static int find_behind(scrstate_t *state, int distance)
{
  int v; /* distance along the segment */

  state->current_segment_index = state->opponent_segment_index;
  v = W(state->opponent_sub_segment_progress - distance);
  if (v < 0)
  {
    retreat_segment(state);
    load_segment_configuration(state, state->current_segment_index);
    v = W(v + (state->track_mode_parameter << 8));
  }
  state->opponent_rear_distance = v;
  state->opponent_rear_segment  = state->current_segment_index;
  return v;
}

/**
 * processTrackCharacteristics: Find the edges of the road
 *
 * Puts the edges of the road at two places along the current segment in points
 * 0 to 3 of track_coordinates_x and track_coordinates_y: left and right, then
 * the next two.
 *
 * \param[in] distance Cross-section of the segment.
 */
void find_road_edges(scrstate_t *state, int distance)
{
  const u8 *p;      /* shape of the segment */
  int       offset; /* offset of the next point in the shape */
  int       i;      /* point in the shape */
  int       point;  /* point to set */

  p = geometry(state->geometry_database_offset);
  if (state->reverse_direction_flag)
    distance = state->track_mode_parameter - distance - 1;
  offset = distance * 8 + p[0] + 7;
  for (i = 0; i < 4; i++)
  {
    point = state->reverse_direction_flag ? 3 - i : i;
    centre_transform(state,
                     word_at(p + LOW(offset)),
                     word_at(p + LOW(offset + 2)),
                     &state->track_coordinates_x[point],
                     &state->track_coordinates_y[point]);
    offset += 4;
  }
}

/**
 * Find a value between two others
 *
 * Adds a part of the difference to a base.
 *
 * \param[in] from     First value.
 * \param[in] to       Second value.
 * \param[in] fraction Part of the difference, 0.8 fixed point.
 * \param[in] base     Value to add it to.
 *
 * \return             Sum, 16 bits.
 */
static int between(int from, int to, int fraction, int base)
{
  return W((W(to - from) * fraction >> 8) + base);
}

/**
 * interpolateCoordinatePair: Set a point between two others
 *
 * Sets a point part of the way from point a to point b or, if beyond, the same
 * way on from point b.
 *
 * \param[in] to       Point to set.
 * \param[in] a        First point.
 * \param[in] b        Second point.
 * \param[in] fraction Part of the way, 0.8 fixed point.
 * \param[in] beyond   Non-zero to start from point b.
 */
void interpolate_point(
    scrstate_t *state, int to, int a, int b, int fraction, int beyond)
{
  int *x; /* places across */
  int *y; /* places away */

  x     = state->track_coordinates_x;
  y     = state->track_coordinates_y;
  x[to] = between(x[a], x[b], fraction, x[beyond ? b : a]);
  y[to] = between(y[a], y[b], fraction, y[beyond ? b : a]);
}

/**
 * calculateAndStoreBounds: Find the height of the road
 *
 * Finds the height at a place across the road, between the current points.
 *
 * \param[in] point  Heights of the edges, at the near and far ends.
 * \param[in] across Place across the road, 0 to $FF.
 *
 * \return           Height in the units of the wheels.
 */
static int ground_at(scrstate_t *state, const int *point, int across)
{
  state->lateral_track_position = LOW(across);
  return W(surface_height(state, point) >> 3);
}

/**
 * Check for a change of height
 *
 * Sets the flag for smoothing if the left edge rises or falls enough.
 *
 * \param[in] point Heights of the edges, at the near and far ends.
 */
static void check_bend(scrstate_t *state, const int *point)
{
  if (absolute(W(point[0] - point[2])) >= 0x14)
    state->curve_smoothing_flag = 0x80;
}

/**
 * setupTrackGeometryForFrame: Find the ground under the opponent
 *
 * Finds the height under each wheel and the points on the road that the car is
 * drawn from. Points 0 to 3 are the road's edges, 4 and 6 the edges beside the
 * front of the car, 5 and 7 its front wheels, and 8 and 10 its rear wheels.
 * Includes calculateRoadEdgeControlPoints.
 */
static void find_ground(scrstate_t *state)
{
  int  distance; /* distance along the segment */
  int  first;    /* first point of the cross-section */
  int  i;        /* point or wheel */
  int  point[6]; /* heights of three cross-sections */
  int  along;    /* distance from the cross-section */
  int  half;     /* half of the car's width */
  int *x;        /* places across */
  int *y;        /* places away */
  int  dx;       /* vector across the car, half as long again */
  int  dy;       /* vector across the car, half as long again */

  distance = find_behind(state, 0x40);
  load_segment_configuration(state, state->current_segment_index);
  transform_segment(state, state->current_segment_index);
  state->track_height_difference =
      LOW(state->camera_rotation_flags - state->segment_slope_flags);

  first = HIGH(distance) * 2;
  for (i = 0; i < 4; i++)
    point[i] = track_point(state, first + i);
  if (first + 4 >= state->track_segment_limit)
  {
    advance_segment(state);
    load_segment_configuration(state, state->current_segment_index);
    for (i = 0; i < 2; i++)
      point[4 + i] = track_point(state, 2 + i);
    retreat_segment(state);
    load_segment_configuration(state, state->current_segment_index);
  }
  else
  {
    for (i = 4; i < 6; i++)
      point[i] = track_point(state, first + i);
  }

  /* The original means to swerve each edge by its own offset, but reads
   * ai_action_timer for the second. */
  find_road_edges(state, HIGH(distance));
  along = LOW(distance) + state->opponent_segment_offset1;
  interpolate_point(state, 4, 0, 2, LOW(along), along > 0xff);
  along = LOW(distance) + state->ai_action_timer;
  interpolate_point(state, 6, 1, 3, LOW(along), along > 0xff);

  along = LOW(distance);
  state->forward_position_intermediate =
      (state->forward_position_intermediate & ~0xff) | along;
  half = game_data[DISTANCE_LOOKUP +
                   (absolute(W(state->opponent_wheel_position[0] -
                               state->opponent_wheel_position[1])) >>
                    4)];
  state->opponent_ground[FRONT_LEFT] =
      ground_at(state, point, state->opponent_lateral_position - half);
  interpolate_point(state, 5, 4, 6, state->opponent_lateral_position - half, 0);
  state->opponent_ground[FRONT_RIGHT] =
      ground_at(state, point, state->opponent_lateral_position + half);
  interpolate_point(state, 7, 4, 6, state->opponent_lateral_position + half, 0);
  check_bend(state, point);

  /* calculateRoadEdgeControlPoints: the rear is square to the front. */
  x   = state->track_coordinates_x;
  y   = state->track_coordinates_y;
  dx  = W(x[7] - x[5]);
  dx += dx >> 1;
  dy  = W(y[7] - y[5]);
  dy += dy >> 1;
  for (i = 0; i < 2; i++)
  {
    x[8 + i * 2] = W(x[5 + i * 2] - dy);
    y[8 + i * 2] = W(y[5 + i * 2] + dx);
  }
  along += 0x80;
  state->forward_position_intermediate =
      (state->forward_position_intermediate & ~0xff) | LOW(along);
  first = along > 0xff ? 2 : 0;
  state->opponent_ground[REAR] =
      ground_at(state, point + first, state->opponent_lateral_position);
  check_bend(state, point + first);
  find_behind(state, 0xff);
}

/**
 * Put the opponent's car above the road
 *
 * Puts it a random height above its segment and lateral position.
 */
void place_opponent(scrstate_t *state)
{
  int height; /* height above the road */
  int i;      /* wheel */

  find_ground(state);
  height = (next_random(&state->random) & 0x7f) + 0x68;
  for (i = 0; i < 3; i++)
    state->opponent_wheel_position[i] = W(state->opponent_ground[i] + height);
}

/**
 * processGameFrame: Move the opponent
 *
 * Runs one step of the opponent, after locate_player(). Does nothing in
 * practice. This is a part of the original routine.
 *
 * \param[in] on_map Result of locate_player().
 */
void update_opponent(scrstate_t *state, int on_map)
{
  state->curve_smoothing_flag = 0;
  if (!NEGATIVE(state->selected_track_in_division))
    return;
  drive(state);
  if (on_map)
  {
    measure_distance(state);
    choose_position(state);
    steer(state);
  }
  find_ground(state);
}
