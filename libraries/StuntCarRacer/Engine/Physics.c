/**
 * Physics.c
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
 * One physics step for the player's car: updateGamePhysics and the routines it
 * calls.
 *
 * Words wrap at 16 bits in the original, so sums are narrowed with W().
 */

#include "StuntCarRacer/Engine/Physics.h"
#include "StuntCarRacer/Engine/State.h"
#include "StuntCarRacer/Engine/Track.h"

/* ----------------------------------------------------------------------- */

#define ATTENUATION 0x107ca

#define GROUND 0x1000 /* height of the ground */

/* ----------------------------------------------------------------------- */

/**
 * Mirror an 8-bit fraction
 *
 * Measures a fraction from the other end, for a segment that runs the other
 * way.
 *
 * \param[in] v Fraction.
 *
 * \return      Mirrored fraction, which is never 0.
 */
static int mirror(int v)
{
  v = LOW(-v);
  return v ? v : 0xff;
}

/**
 * handleSegmentTransition: Move a wheel to the next segment
 *
 * Loads the segment before or after when a wheel is past the end of the
 * current one. Mirrors the fractions if the two segments run in different
 * directions.
 */
static void change_segment(scrstate_t *state)
{
  int back; /* whether the wheel is on the previous segment */

  back = NEGATIVE(HIGH(state->forward_position_intermediate) ^
                  state->reverse_direction_flag);
  if (back)
    retreat_segment(state);
  else
    advance_segment(state);
  load_segment_configuration(state, state->current_segment_index);
  if (!back != !NEGATIVE(state->reverse_direction_flag))
  {
    state->segment_data_index_scaled = LOW(state->track_segment_limit - 4);
    if (state->forward_position_intermediate < 0)
      return;
  }
  else
  {
    state->segment_data_index_scaled = 0;
    if (state->forward_position_intermediate >= 0)
      return;
  }
  state->forward_position_intermediate =
      (state->forward_position_intermediate & ~0xff) |
      mirror(LOW(state->forward_position_intermediate));
  state->lateral_track_position = mirror(state->lateral_track_position);
}

/**
 * Multiply by an 8-bit fraction
 *
 * Rounds negative results as the original does.
 *
 * \param[in] v        Value, 16 bits.
 * \param[in] fraction Fraction, 0.8 fixed point.
 *
 * \return             Product, with 8 more bits of fraction.
 */
static int blend(int v, int fraction)
{
  v = W(v);
  if (v >= 0)
    return v * fraction;
  return -(-v * fraction & ~0xff);
}

/**
 * calculateBilinearTrackInterpolation: Find the height of the road
 *
 * Finds the height between four points, which are on the left and right edges,
 * then the next left and right. The fractions across and along are
 * lateral_track_position and the low byte of forward_position_intermediate.
 *
 * \param[in] point Heights of the four points.
 *
 * \return          Height, times 256.
 */
int surface_height(scrstate_t *state, const int *point)
{
  int near;       /* height at the near end */
  int difference; /* height at the far end, less that at the near end */

  near =
      W(point[1] - point[0]) * state->lateral_track_position + point[0] * 256;
  difference = W(point[3] - point[2]) * state->lateral_track_position +
               point[2] * 256 - near;
  if (difference >= 0x8000 || difference <= -0x8000)
    difference =
        blend(difference >> 3, LOW(state->forward_position_intermediate)) * 8;
  else
    difference = blend(difference, LOW(state->forward_position_intermediate));
  return (difference >> 8) + near;
}

/**
 * checkLateralBoundsAndBounce: Find the height beside the road
 *
 * A wheel just off the edge hangs a little lower than the road. Farther out it
 * is over the ground, and rendering_order_mode counts such wheels from its top
 * bit down.
 *
 * \param[in] height Height of the edge, times 256.
 *
 * \return           Height under the wheel, times 256.
 */
static int edge_height(scrstate_t *state, int height)
{
  int distance; /* distance from the edge */
  int lower;    /* height a little below the edge */

  distance = state->lateral_position_out_of_bounds;
  if (distance >= 0)
    distance = W(0x180 - distance);
  distance = absolute(distance);
  lower    = height - (LOW(distance) << 4) - 0x100;
  if (distance > 0x30 || lower < GROUND)
  {
    state->rendering_order_mode = state->rendering_order_mode >> 1 | 0x80;
    return GROUND;
  }
  state->wheel_bounce_phase_accumulator =
      NEGATIVE(HIGH(state->lateral_position_out_of_bounds) ^
               state->reverse_direction_flag)
          ? 0x80
          : 0x40;
  return lower;
}

/**
 * updateWheelHeightsFromTrack: Find the ground under each wheel
 *
 * Finds the place of each wheel on the road, then the height there. At low
 * speed it smooths out the bumps. Includes updateCarWorldPositionCoordinate.
 */
static void update_wheel_heights(scrstate_t *state)
{
  int v;        /* pitch, then place of the wheel, then height */
  int smooth;   /* whether the car is level enough to smooth the bumps */
  int wheel;    /* wheel */
  int first;    /* first point of the cross-section */
  int i;        /* point */
  int point[4]; /* heights of the edges around the wheel */

  v = state->camera_angle[X] >> 8;
  smooth =
      (v > -6 && v < 6) || v == -0x80; /* the original cannot negate -0x80 */
  state->current_segment_index = state->player_segment_index;
  load_segment_configuration(state, state->current_segment_index);
  state->rendering_order_mode = 0;
  for (wheel = REAR; wheel >= FRONT_LEFT; wheel--)
  {
    if (state->current_segment_index != state->player_segment_index)
    {
      state->current_segment_index = state->player_segment_index;
      load_segment_configuration(state, state->current_segment_index);
    }
    v = W((state->wheel_corner_x[wheel] >> 4) + state->lateral_road_position);
    if (v >= 0 && v < 0x180)
    {
      v = scale(v, state->segment_orientation_primary << 7);
      if (v > 0xff)
        v = 0xff;
    }
    else
    {
      state->wheel_out_of_lateral_bounds_flag |= 0x80;
      state->lateral_position_out_of_bounds    = v;
      v                                        = v < 0 ? 0 : 0xff;
    }
    state->lateral_track_position = v;
    if (wheel == REAR)
      state->player_lateral_position =
          NEGATIVE(state->reverse_direction_flag) ? v ^ 0xff : v;

    v = scale(state->wheel_corner_y[wheel] >> 3,
              state->segment_orientation_alternate << 7);
    v = W(v + state->forward_road_position);
    state->forward_position_intermediate = v;
    state->segment_data_index_scaled     = LOW(HIGH(v) << 1);
    if (NEGATIVE(state->segment_data_index_scaled) ||
        state->segment_data_index_scaled >= (s8)state->max_segment_index)
      change_segment(state);

    if (NEGATIVE(state->reverse_direction_flag))
    {
      first = state->track_segment_limit - state->segment_data_index_scaled - 4;
      for (i = 0; i < 4; i++)
        point[3 - i] = track_point(state, LOW(first + i));
    }
    else
    {
      for (i = 0; i < 4; i++)
        point[i] =
            track_point(state, LOW(state->segment_data_index_scaled + i));
    }
    v = surface_height(state, point);
    if (NEGATIVE(state->wheel_out_of_lateral_bounds_flag))
      v = edge_height(state, v);
    state->wheel_out_of_lateral_bounds_flag &= 0x7f;
    /* At low speed, smooth out the bumps. */
    if (state->car_speed_magnitude < 0x0a00 && smooth)
      v = (int)(((uint64_t)(u32)v + (u32)state->wheel_height[wheel]) >> 1);
    state->wheel_height[wheel] = v;
  }
}

/* ----------------------------------------------------------------------- */

/**
 * Multiply some entries of the matrix
 *
 * Multiplies each of a series of entries by the same value.
 *
 * \param[in] first First entry.
 * \param[in] last  Last entry.
 * \param[in] step  Entries from one to the next.
 * \param[in] by    Multiplier, 1.15 fixed point.
 */
static void multiply_matrix(
    scrstate_t *state, int first, int last, int step, int by)
{
  for (; first <= last; first += step)
    state->matrix[first] = scale(state->matrix[first], by);
}

/**
 * calculateTransformMatrices: Work out the rotations
 *
 * Makes the products of the sines and cosines of the car's angles, and of its
 * angle to the road. Entries are numbered in words from lbL00DB30.
 */
void calculate_matrices(scrstate_t *state)
{
  int *m;     /* matrix */
  int  angle; /* yaw relative to the road */
  int  sin_x; /* sine of the pitch */
  int  cos_x; /* cosine of the pitch */
  int  cos_z; /* cosine of the roll */
  int  sin_z; /* sine of the roll */

  m       = state->matrix;
  m[0x02] = m[0x06] = m[0x07] = m[0x0a] = m[0x0b] =
      sine(state->camera_angle[Y]);
  m[0x03] = m[0x08] = m[0x09] = m[0x0c] = m[0x0d] =
      cosine(state->camera_angle[Y]);
  angle   = state->camera_angle[Y] - state->segment_target_angle;
  m[0x1a] = m[0x21] = m[0x22] = sine(angle);
  m[0x1c] = m[0x1f] = m[0x23] = cosine(angle);
  m[0x04] = sin_x = sine(state->camera_angle[X]);
  m[0x05] = m[0x0e] = m[0x0f] = cos_x = cosine(state->camera_angle[X]);
  m[0x11] = cos_z = cosine(state->camera_angle[Z]);
  m[0x10] = sin_z = sine(state->camera_angle[Z]);

  multiply_matrix(state, 0x06, 0x09, 1, sin_x);
  multiply_matrix(state, 0x1a, 0x1c, 2, sin_x);
  m[0x00] = m[0x06];
  m[0x01] = m[0x08];
  multiply_matrix(state, 0x02, 0x03, 1, cos_x);
  multiply_matrix(state, 0x22, 0x23, 1, cos_x);
  multiply_matrix(state, 0x06, 0x0e, 2, sin_z);
  multiply_matrix(state, 0x1a, 0x1c, 2, sin_z);
  multiply_matrix(state, 0x07, 0x0f, 2, cos_z);
  multiply_matrix(state, 0x1f, 0x21, 2, cos_z);

  m[0x14] = W(m[0x0c] - m[0x07]);
  m[0x15] = W(-m[0x09] - m[0x0a]);
  m[0x16] = W(m[0x0d] + m[0x06]);
  m[0x17] = W(m[0x08] - m[0x0b]);
  m[0x18] = W(-m[0x0e]);
  m[0x12] = W(-m[0x10]);
}

/**
 * calculateWheelCornerPositions: Find where the wheels are
 *
 * Finds the place of each wheel relative to the car, turned to the direction
 * of the road.
 */
static void calculate_wheel_corners(scrstate_t *state)
{
  const int *m;      /* matrix */
  int        side_x; /* vector to the right wheel, across the road */
  int        side_y; /* vector to the right wheel, along the road */
  int        x;      /* vector to the front, across the road */
  int        y;      /* vector to the front, along the road */

  m                                  = state->matrix;
  side_x                             = W((m[0x1f] >> 1) - (m[0x1a] >> 1)) >> 5;
  side_y                             = W((m[0x1c] >> 1) - (m[0x21] >> 1)) >> 5;
  x                                  = m[0x22] >> 5;
  y                                  = m[0x23] >> 5;
  state->wheel_corner_x[REAR]        = -x;
  state->wheel_corner_y[REAR]        = -y;
  state->wheel_corner_x[FRONT_LEFT]  = x - side_x;
  state->wheel_corner_y[FRONT_LEFT]  = y - side_y;
  state->wheel_corner_x[FRONT_RIGHT] = x + side_x;
  state->wheel_corner_y[FRONT_RIGHT] = y + side_y;
}

/**
 * Multiply a vector by three entries of the matrix
 *
 * Makes one component of a rotated vector.
 *
 * \param[in] v Vector.
 * \param[in] a Entry for the first component.
 * \param[in] b Entry for the second component.
 * \param[in] c Entry for the third component.
 *
 * \return      Sum of the products, 16 bits.
 */
static int dot(scrstate_t *state, const int *v, int a, int b, int c)
{
  return W(scale(v[0], state->matrix[a]) + scale(v[1], state->matrix[b]) +
           scale(v[2], state->matrix[c]));
}

/**
 * transformWorldCoordinates: Find the speed along the car's axes
 *
 * Turns the speed in the world to the car's axes. The original leaves the y
 * component alone.
 */
static void calculate_local_velocity(scrstate_t *state)
{
  state->car_local_velocity[X] =
      dot(state, state->world_speed, 0x16, 0x18, 0x17);
  state->car_local_velocity[Z] =
      dot(state, state->world_speed, 0x02, 0x04, 0x03);
}

/**
 * calculateViewAngles: Find gravity along the car's axes
 *
 * Splits a constant force between the axes.
 */
static void calculate_gravity(scrstate_t *state)
{
  state->base_roll_angle       = scale(-0x13d, state->matrix[0x0f]);
  state->additional_yaw_offset = scale(-0x13d, state->matrix[0x04]);
  state->base_target_roll      = scale(0x13d, state->matrix[0x0e]);
}

/**
 * calculateSecondaryCoordinates: Turn the forces to the world's axes
 *
 * Turns the forces on the car from its own axes.
 */
static void calculate_world_acceleration(scrstate_t *state)
{
  int force[3]; /* forces along the car's axes */

  force[0]                     = state->adjusted_roll_angle;
  force[1]                     = state->adjusted_pitch_angle;
  force[2]                     = state->adjusted_yaw_angle;
  state->world_acceleration[X] = dot(state, force, 0x16, 0x14, 0x02);
  state->world_acceleration[Y] = dot(state, force, 0x18, 0x0f, 0x04);
  state->world_acceleration[Z] = dot(state, force, 0x17, 0x15, 0x03);
}

/**
 * calculateTertiaryCoordinates: Find the change of the angles
 *
 * Turns the speeds of rotation about the car's axes into speeds of the
 * camera's angles.
 */
static void calculate_angular_velocity(scrstate_t *state)
{
  const int *m; /* matrix */
  const int *r; /* speeds of rotation */
  int       *v; /* speeds of the angles */

  m    = state->matrix;
  r    = state->rotation_speed;
  v    = state->transformed_angular_velocity;
  v[X] = W(scale(r[X], m[0x11]) + scale(r[Y], m[0x12]));
  v[Y] = W(scale(r[X], m[0x10]) + scale(r[Y], m[0x11]));
  v[Z] = W(scale(v[Y], m[0x04]) + r[Z]);
}

/* ----------------------------------------------------------------------- */

/**
 * Find how fast the wheels turn
 *
 * Follows the speed of the car while it is on the ground. In the air the
 * wheels slow down.
 */
static void update_wheel_speed(scrstate_t *state)
{
  int speed; /* speed of the car */

  speed                      = absolute(state->car_local_velocity[Z]);
  state->car_speed_magnitude = W(speed);
  if (!state->wheel_movement_active)
  {
    state->wheel_speed -= state->wheel_speed >> 5;
  }
  else if (speed < 0x800)
  {
    state->wheel_speed = speed << 3 & 0xffff;
  }
  else
  {
    speed              = speed * 2 + 0x3000;
    state->wheel_speed = speed > 0xffff ? 0xff00 : speed;
  }
}

/**
 * Turn the car towards the road's direction
 *
 * Turns the car directly, without a force. The closer it is to the direction
 * of the road, the slower it turns.
 *
 * \param[in] angle Angle from the car to the road.
 */
static void steer_to_road(scrstate_t *state, int angle)
{
  int distance; /* angle without its sign */
  int turn;     /* speed of the turn */
  int strength; /* how far from the road's direction, up to $FF */

  state->steering_input_direction = HIGH(angle);
  distance                        = state->segment_progress_distance;
  turn                            = W(distance - 0x1e00);
  if (distance < 0x100 || turn < 0)
  {
    strength = distance < 0x100 ? distance : 0xff;
    turn     = W(absolute(state->car_local_velocity[Z]) + 0x0a00);
    if (turn < 0)
      turn = 0x7f00;
    turn = scale(turn, strength << 7) >> 7;
    if (LOW(turn) == 0)
      turn++;
  }
  if (angle < 0)
    turn = -turn;
  state->camera_angle[Y] = W(state->camera_angle[Y] + per_step(turn));
}

/**
 * Work out the steering
 *
 * Turns the car with the player's steering and with the bends, which the car
 * follows on its own to some extent. Without steering on a straight segment,
 * or if the car points too far from the road, turns it towards the road.
 */
static void calculate_steering(scrstate_t *state)
{
  static const s16 offset[3] = {0, 0xd9, -0xd9};
  int              angle;    /* angle from the car to the road */
  int              distance; /* angle without its sign */
  int              response; /* speed of the turn that the steering asks for */
  int              amount;   /* strength of the steering */
  int              steered;  /* whether the player or a bend steers */
  int opposite; /* whether the player steers away from the road's direction */

  state->current_segment_index = state->player_segment_index;
  load_segment_configuration(state, state->current_segment_index);
  angle = W(state->segment_target_angle - state->camera_angle[Y]) ^
          state->reverse_direction_flag << 8;
  if (NEGATIVE(state->segment_steering_flags))
    angle += offset[state->track_direction_inversion_flag ==
                            state->reverse_direction_flag
                        ? 1
                        : 2];
  angle                            = W(angle);
  distance                         = absolute(angle) & 0xffff;
  state->segment_progress_distance = distance;
  state->steering_scale_factor     = distance < 0x800 ? distance << 4 : 0x7fff;
  if (LOW(state->track_mode_parameter - HIGH(state->track_progression_byte)) <
      2)
  {
    advance_segment(state);
    load_segment_configuration(state, state->current_segment_index);
  }
  state->track_direction_multiplier =
      state->track_direction_inversion_flag ^ state->reverse_direction_flag;

  response = 0;
  amount   = state->segment_base_steering_offset;
  steered  = 1;
  if (state->steering_input_direction)
  {
    opposite = NEGATIVE(HIGH(angle) ^ state->steering_input_direction);
    if (!NEGATIVE(state->segment_steering_flags))
    {
      if (!opposite)
        amount += HIGH(state->steering_scale_factor);
    }
    else if (NEGATIVE(state->steering_input_direction ^
                      state->track_direction_multiplier))
    {
      state->steering_input_direction  = state->track_direction_multiplier;
      amount                          -= 0x23;
    }
    else
    {
      amount += 0x2d;
      if (!opposite)
        amount += HIGH(state->steering_scale_factor);
    }
  }
  else if (NEGATIVE(state->segment_steering_flags))
  {
    state->steering_input_direction = state->track_direction_multiplier;
  }
  else
  {
    steered = 0;
  }
  if (!steered)
  {
    steer_to_road(state, angle);
  }
  else
  {
    response = scale(state->car_local_velocity[Z], LOW(amount) << 7);
    if (NEGATIVE(state->steering_input_direction))
      response = W(-response);
    response >>= 3;
    if (distance >= 0x1e00)
      steer_to_road(state, angle);
  }
  state->angular_acceleration[Y] =
      state->wheel_movement_active ? W(response - state->rotation_speed[Y]) : 0;
}

/* ----------------------------------------------------------------------- */

/**
 * calculateExpectedTrackSurfaceHeights: Find the wheels' mountings
 *
 * Finds the height of each wheel's mounting from the height, pitch and roll of
 * the car.
 */
static void calculate_wheel_mountings(scrstate_t *state)
{
  int pitch; /* height of the front above the middle */
  int roll;  /* height of the left above the middle */
  int y;     /* height of the car */

  pitch                             = sine(state->camera_angle[X]) * 16;
  roll                              = sine(state->camera_angle[Z]) * 8;
  y                                 = state->camera_world[Y];
  state->track_surface[REAR]        = (y - pitch) >> 8;
  state->track_surface[FRONT_RIGHT] = (y + pitch - roll) >> 8;
  state->track_surface[FRONT_LEFT]  = (y + pitch + roll) >> 8;
}

/**
 * Press the spring of a wheel
 *
 * Finds how far the spring is pressed and its force, which includes damping.
 * Counts a hard impact and adds the damage it does. Includes
 * applyMomentumAmplification.
 *
 * \param[in] wheel Wheel.
 */
static void update_wheel(scrstate_t *state, int wheel)
{
  int travel;   /* how far the spring is pressed */
  int velocity; /* force of the spring */
  int old;      /* force of the spring in the last step */
  int excess;   /* force beyond what the car can take */
  int force;    /* damage */

  travel = state->wheel_height[wheel] - state->track_surface[wheel] -
           state->track_offset_adjustment;
  state->suspension_travel[wheel] = travel;
  if (travel < -0x300)
    travel = -0x300;
  if (travel > 0x1400)
    travel = 0x1400;
  state->clamped_suspension[wheel] = travel;
  velocity =
      W(travel -
        state->previous_suspension[wheel]); /* applyMomentumAmplification */
  velocity = W((velocity * (0x114 * FRAMERATE_MULTIPLIER) >> 8) + travel);
  state->previous_suspension[wheel] = travel;
  if (velocity < 0)
  {
    state->suspension_velocity[wheel]   = 0;
    state->high_compression_frame_count = 0;
    return;
  }
  old                               = state->suspension_velocity[wheel];
  state->suspension_velocity[wheel] = velocity;
  if (velocity >= 0x400 && old < 0x200)
    state->hard_impact_count++;

  excess = W(velocity - (state->track_width_multiplier << 8));
  if (excess < 0x700)
  {
    state->high_compression_frame_count = 0;
    return;
  }
  if (excess >= state->max_compression_velocity)
    state->max_compression_velocity = excess;
  if (!NEGATIVE(state->frame_throttle_flag))
  {
    state->high_compression_frame_count =
        LOW(state->high_compression_frame_count + 1);
    if ((s8)state->high_compression_frame_count < (s8)state->damage_frame_limit)
    {
      force  = (excess - 0x600) >> 8;
      force += (force >> 1) + state->accumulated_force[wheel];
      state->accumulated_force[wheel]   = force > 0xff ? 0xff : force;
      state->damage_accumulation_active = 0x80;
    }
  }
  if (velocity >= 0x1200)
    state->suspension_velocity[wheel] = 0x1200 - 1;
}

/**
 * Limit a displacement to 8 bits
 *
 * Takes the sign away as well.
 *
 * \param[in] v Displacement.
 *
 * \return      Size of the displacement, 0 to $FF.
 */
static int limit_displacement(int v)
{
  v = absolute(v);
  if (v >= 0x100)
    return 0xff;
  return LOW(v);
}

/**
 * Find the force of the springs along an axis
 *
 * Multiplies the average force of the springs by the direction of an axis.
 *
 * \param[in] component Size of the component, 0.8 fixed point.
 * \param[in] sign      Negative for a negative component.
 *
 * \return              Force along the axis.
 */
static int spring_angle(scrstate_t *state, int component, int sign)
{
  if (sign < 0)
    component = -component;
  return scale(state->average_wheel_velocity, W(component * 128));
}

/**
 * calculateSuspensionSpringForces: Split the springs' force
 *
 * Splits the force of the springs between the axes, from the tilt of the car
 * to the ground.
 */
static void calculate_spring_forces(scrstate_t *state)
{
  const u8  *attenuation; /* table of cosines for the tilt */
  const int *t;           /* how far each spring is pressed */
  int        pitch;       /* tilt from front to rear */
  int        roll;        /* tilt from left to right */
  int        along;       /* cosine of the pitch */

  attenuation                 = game_data + ATTENUATION;
  t                           = state->suspension_travel;
  state->pitch_reference_zero = 0;
  pitch = W((((t[FRONT_LEFT] + t[FRONT_RIGHT]) >> 1) - t[REAR]) >> 4);
  state->pitch_displacement     = W(pitch ^ 0x8000);
  pitch                         = limit_displacement(pitch);
  roll                          = W((t[FRONT_LEFT] - t[FRONT_RIGHT]) >> 3);
  state->roll_displacement      = roll;
  roll                          = limit_displacement(roll);
  along                         = attenuation[pitch >> 1];
  state->yaw_spring_component   = pitch;
  state->pitch_spring_component = along * attenuation[roll >> 1] >> 8;
  state->roll_spring_component  = along * roll >> 8;
  state->roll_spring_angle      = spring_angle(
      state, state->roll_spring_component, state->roll_displacement);
  state->pitch_spring_angle =
      spring_angle(state, state->pitch_spring_component, 0);
  state->yaw_spring_angle = spring_angle(
      state, state->yaw_spring_component, state->pitch_displacement);
}

/**
 * Tip a car in the air forward
 *
 * Sets the speed at which the nose drops. Two of the tracks have their own
 * rules for a car which points down.
 */
static void tip_forward(scrstate_t *state)
{
  int rate; /* speed to rotate at */

  rate = -0x80;
  if (state->camera_angle[X] >= 0x1000)
    rate = -0x100;
  if (state->camera_angle[X] < 0)
  {
    if (state->current_track_id == 4)
      rate = -8;
    else if (state->current_track_id != 7)
      return;
  }
  rate = W(rate - state->target_pitch_rate);
  if (rate >= 0)
    return;
  if (state->rotation_speed[X] >= -0x100)
    state->target_pitch_rate = rate;
}

/* ----------------------------------------------------------------------- */

/**
 * adjustCarHeightToTrack: Lower the car by its chains
 *
 * Pulls the car towards a height above the track.
 *
 * \param[in] target High byte of the height to reach.
 *
 * \return           Height left to drop, as a signed byte.
 */
static int lower_car(scrstate_t *state, int target)
{
  int height; /* height above the target */
  int pull;   /* force of the chains */

  height = W(state->car_height_position - state->track_surface_height -
             (target << 8));
  pull   = W((height >> 3) - 0x100);
  if (pull < 0 && pull < -0x200)
    pull = -0x200;
  state->pitch_spring_angle = W(state->pitch_spring_angle - pull);
  return (s8)(HIGH(height) + 2);
}

/**
 * updateRaceStartRoll: Roll the car level
 *
 * Rolls the car to match the slope of the chains, until it is level.
 *
 * \param[in] rate Speed of the roll.
 *
 * \return         Non-zero when the roll has finished.
 */
static int roll_car(scrstate_t *state, int rate)
{
  int target; /* high byte of the roll at the end */

  target = 0x0c;
  if (NEGATIVE(state->track_side_indicator))
  {
    rate   = -rate;
    target = 0xf4;
  }
  if (HIGH(state->race_start_roll) != target)
    state->race_start_roll =
        W(state->race_start_roll + per_step(W(rate * 256)));
  state->camera_angle[Z] =
      W(state->race_start_roll - (state->offset_from_road_center * 32));
  state->target_pitch_rate = 0;
  return HIGH(state->race_start_roll) == target;
}

/**
 * handleRaceStartCountdown: Run the start of the race
 *
 * Lowers the car on its chains, rolls it level, shows the message, then counts
 * down and releases it. After a crash the player releases it with the fire
 * button.
 *
 * Conv: The two-computer track swap is left out.
 */
static void update_race_start(scrstate_t *state)
{
  int timer; /* countdown, which also tells the stage */

  timer = state->race_start_timer;
  if (timer == 0)
    return;
  if (timer >= 0xe5)
  {
    if (timer == 0xe5)
    {
      roll_car(state, 0);
      if (lower_car(state, 3) < 0)
        return;
    }
    else
    {
      state->race_start_roll =
          NEGATIVE(state->track_side_indicator) ? -0x2800 : 0x2800;
    }
    if (!NEGATIVE(state->frame_throttle_flag))
      state->race_start_timer--;
    return;
  }
  if (timer == 0xe4)
  {
    lower_car(state, 4);
    if (!roll_car(state, -1))
      return;
    timer = LOW((next_random(&state->random) & 0x1f) + 0xa0);
    if (!NEGATIVE(state->selected_track_in_division))
      timer = 0x8c;
    state->race_start_timer = timer;
    if (state->crash_recovery_timer)
      state->crash_recovery_timer = 0x32;
    state->game_message_active_flag = 0x80;
    state->game_message_index =
        NEGATIVE(state->race_start_complete) ? 0x3c : 0x2c;
    state->game_message_mode = 4;
    return;
  }
  roll_car(state, 0);
  lower_car(state, 2);
  if (!NEGATIVE(state->frame_throttle_flag) && state->race_start_timer > 1)
    state->race_start_timer--;
  if (state->race_start_complete ? state->race_active_flag
                                 : NEGATIVE(state->race_start_timer))
    return;
  state->race_start_timer         = 0;
  state->off_track_state_flags    = 0;
  state->game_message_active_flag = 0;
  state->race_start_complete      = 0x80;
}

/* ----------------------------------------------------------------------- */

/**
 * applyOpponentCollisionForces: Apply a collision
 *
 * Adds the forces of a collision with the opponent to both cars, and plays the
 * sound if it was not played a moment ago.
 */
static void apply_collision_forces(scrstate_t *state)
{
  int v; /* speed of the opponent, then force on its wheels */
  int i; /* wheel */

  if (state->collision_sound_cooldown)
    state->collision_sound_cooldown--;
  if (!state->collision_active_flag)
    return;
  state->collision_active_flag = 0;
  v = W(state->ai_current_speed - state->forward_opponent_collision_force);
  state->ai_current_speed = v < 0 ? 0 : v;
  v                       = state->vertical_opponent_collision_force >> 4;
  for (i = 0; i < 3; i++)
    state->opponent_wheel_velocity[i] =
        W(state->opponent_wheel_velocity[i] - v);
  state->roll_spring_angle =
      W(state->roll_spring_angle + state->lateral_opponent_collision_force);
  state->pitch_spring_angle =
      W(state->pitch_spring_angle + state->vertical_opponent_collision_force);
  state->yaw_spring_angle =
      W(state->yaw_spring_angle + state->forward_opponent_collision_force);
  state->lateral_opponent_collision_force  = 0;
  state->vertical_opponent_collision_force = 0;
  state->forward_opponent_collision_force  = 0;
  if (state->collision_sound_cooldown)
    return;
  scr_play_sample(state, SCR_SAMPLE_COLLISION);
  state->collision_sound_cooldown = 5 * FRAMERATE_MULTIPLIER;
}

/**
 * Play the sound of an impact
 *
 * Plays it after a hard impact, at a volume that suits it, if it was not
 * played a moment ago.
 */
static void play_impact(scrstate_t *state)
{
  int volume; /* volume of the sample */

  if (state->impact_sound_cooldown_timer)
    state->impact_sound_cooldown_timer--;
  if (!state->hard_impact_count)
    return;
  volume = HIGH(state->max_compression_velocity);
  if (volume < 7)
    volume = 7;
  volume                      = LOW(volume << 2);
  state->sample_impact_volume = volume > 0x40 ? 0x40 : volume;
  if (state->impact_sound_cooldown_timer)
    return;
  scr_play_sample(state, SCR_SAMPLE_IMPACT);
  state->impact_sound_cooldown_timer = 5 * FRAMERATE_MULTIPLIER;
}

/**
 * updateWheelSuspensionPhysics: Move the springs
 *
 * Presses the springs, finds the forces and rotations that they cause, then
 * adds the start of the race and collisions.
 */
static void update_suspension(scrstate_t *state)
{
  const int *velocity; /* forces of the springs */
  int        front;    /* average force of the front springs */
  int        tilt;     /* force of the left spring, less that of the right */
  int        roll;     /* speed of the roll that this causes */

  velocity                        = state->suspension_velocity;
  state->hard_impact_count        = 0;
  state->max_compression_velocity = LOW(state->max_compression_velocity);
  update_wheel(state, FRONT_LEFT);
  update_wheel(state, FRONT_RIGHT);
  update_wheel(state, REAR);
  front = W(velocity[FRONT_LEFT] + velocity[FRONT_RIGHT]) >> 1;
  state->average_wheel_velocity = W(front + velocity[REAR]) >> 1;
  calculate_spring_forces(state);

  tilt = W(velocity[FRONT_LEFT] - velocity[FRONT_RIGHT]);
  roll = absolute(W(tilt * 3));
  if (roll > 0x1000)
    roll = 0x1000;
  state->target_roll_rate  = tilt < 0 ? W(-roll) : roll;
  state->target_pitch_rate = W(front - velocity[REAR]);
  state->wheel_movement_active =
      HIGH(state->average_wheel_velocity) | LOW(state->average_wheel_velocity);
  if (!state->wheel_movement_active && !state->race_start_timer)
    tip_forward(state);
  update_race_start(state);
  state->track_yaw_spring_angle = state->yaw_spring_angle;
  apply_collision_forces(state);
  play_impact(state);
}

/**
 * getSteeringMultiplier: Find the grip of the tyres
 *
 * This is the most force that the tyres can pass to the road. There is none in
 * the air.
 *
 * \return Grip, 0 to $FFFF.
 */
static int grip(scrstate_t *state)
{
  return state->wheel_movement_active ? state->pitch_spring_angle << 1 & 0xffff
                                      : 0;
}

/**
 * updateCarOrientation: Add up the forces on the car
 *
 * Adds gravity, the springs and the engine along each axis. The grip of the
 * tyres limits the engine's force and decides whether the car slides sideways.
 * Includes calculateRollAngleTransition.
 */
static void calculate_forces(scrstate_t *state)
{
  int drive; /* force of the engine or the brakes */
  int v;     /* high bytes of the force and the speed */
  int limit; /* grip of the tyres */
  int side;  /* force to the side */

  state->adjusted_pitch_angle =
      W(state->base_roll_angle + state->pitch_spring_angle);
  drive = state->gas_output_accumulator_value;
  v     = HIGH(drive) | HIGH(state->car_local_velocity[Z]);
  if (!NEGATIVE(v) && LOW(drive))
    drive = W(drive - v);
  limit = grip(state);
  if ((absolute(drive) & 0xffff) >= limit)
    drive = W(drive < 0 ? -limit : limit);
  state->gas_output_accumulator_value = drive;
  state->adjusted_yaw_angle =
      W(drive + state->yaw_spring_angle + state->additional_yaw_offset);

  side = W(state->base_target_roll + state->roll_spring_angle);
  if ((absolute(W(side - state->car_local_velocity[X])) & 0xffff) >= limit)
  {
    state->adjusted_roll_angle =
        W(state->car_local_velocity[X] < 0 ? side + limit : side - limit);
    state->roll_transition_flag = 0x80;
  }
  else
  {
    state->adjusted_roll_angle =
        W(state->roll_spring_angle - state->car_local_velocity[X]);
    state->roll_transition_flag = 0;
  }
}

/**
 * updateCollisionState: Slow the car
 *
 * Slows the car by the drag of the air, or much more by scraping along the
 * ground. There is less drag close behind the opponent.
 */
static void apply_drag(scrstate_t *state)
{
  int v;     /* slope of the car, then size of a speed */
  int drag;  /* drag for each unit of speed */
  int shift; /* places to shift the drag to the right */
  int i;     /* axis */

  v = HIGH(state->track_yaw_spring_angle);
  if (NEGATIVE(v))
    v ^= 0xff;
  drag = 0x6000;
  if (state->wheel_movement_active &&
      (v >= 3 || NEGATIVE(state->off_track_state_flags)))
  {
    shift = 1;
  }
  else if ((state->wheel_movement_active &&
            HIGH(state->track_offset_adjustment)) ||
           state->race_start_timer)
  {
    shift = 3;
  }
  else
  {
    shift = 5;
    drag  = absolute(state->car_local_velocity[X]);
    for (i = Y; i <= Z; i++)
    {
      v = absolute(state->car_local_velocity[i]);
      if (v > drag)
        drag = v;
    }
    if (NEGATIVE(state->drafting_timer) &&
        !NEGATIVE(state->opponent_ahead_flag))
      drag = drag < 0x0a00 ? 0 : drag - 0x0a00;
  }
  for (i = X; i <= Z; i++)
  {
    v                            = state->world_speed[i] * drag >> 16 >> shift;
    state->world_acceleration[i] = W(state->world_acceleration[i] - v);
  }
}

/**
 * updateVelocityDamping: Find the change of the rotation
 *
 * Adds what the springs and the engine ask for, less damping, which is weaker
 * in the air.
 */
static void calculate_angular_acceleration(scrstate_t *state)
{
  int shift; /* places to shift the damping to the right */
  int pitch; /* acceleration of the pitch */

  shift = state->wheel_movement_active ? 1 : 4;
  pitch = state->target_pitch_rate - (state->rotation_speed[X] >> shift);
  if (state->wheel_movement_active)
    pitch += state->adjusted_yaw_angle >> 2;
  state->angular_acceleration[X] = W(pitch);
  state->angular_acceleration[Z] =
      W(state->target_roll_rate - (state->rotation_speed[Z] >> shift));
}

/* ----------------------------------------------------------------------- */

/**
 * applyVelocityIntegration: Add one step of acceleration
 *
 * Serves both the speed and the rotation. Includes
 * integrateVelocityComponents.
 *
 * \param[in,out] speed        Speed on each axis.
 * \param[in]     acceleration Acceleration on each axis.
 */
static void integrate(int *speed, const int *acceleration)
{
  int i; /* axis */

  for (i = X; i <= Z; i++)
    speed[i] = W(speed[i] + per_step(acceleration[i]));
}

/**
 * Keep a camera angle within limits
 *
 * Stops the rotation as well, if it would take the angle past the limit.
 *
 * \param[in] axis    Axis of the angle.
 * \param[in] highest Highest angle.
 * \param[in] lowest  Lowest angle.
 */
static void limit_angle(scrstate_t *state, int axis, int highest, int lowest)
{
  int angle; /* angle */
  int limit; /* limit that it has passed */

  angle = state->camera_angle[axis];
  if (angle >= 0 ? angle <= highest : angle > lowest)
    return;
  limit                     = angle >= 0 ? highest : lowest;
  state->camera_angle[axis] = limit;
  if ((limit ^ state->rotation_speed[axis]) >= 0)
    state->rotation_speed[axis] = 0;
}

/**
 * updateWorldPosition: Move the car
 *
 * Adds the speeds to the position and the angles, and keeps them within
 * limits. The limits are closer for a car which lies on the ground beside the
 * track.
 */
static void update_position(scrstate_t *state)
{
  int i;       /* axis */
  int highest; /* highest angle */
  int lowest;  /* lowest angle */
  int v;       /* high byte of the pitch */

  state->camera_world[X] += per_step(state->world_speed[X]) * 64;
  state->camera_world[Y] += per_step(state->world_speed[Y]) * 128;
  state->camera_world[Z] += per_step(state->world_speed[Z]) * 64;
  if (state->camera_world[Y] >> 16 >= 1000)
    state->camera_world[Y] = 1000 << 16 | (state->camera_world[Y] & 0xffff);
  for (i = X; i <= Z; i++)
    state->camera_angle[i] =
        W(state->camera_angle[i] +
          per_step(state->transformed_angular_velocity[i]));

  highest = 0x2c00;
  lowest  = -0x2d00;
  if (NEGATIVE(state->race_completion_check_flag) &&
      state->rendering_order_mode == 0xe0)
  {
    highest = 0x0a00;
    lowest  = -0x0b00;
  }
  limit_angle(state, X, highest, lowest);
  limit_angle(state, Z, highest, lowest);
  v                        = state->camera_angle[X] >> 8;
  state->steep_pitch_flag &= 0x7f;
  if (v >= 0x0f || v <= -0x0f)
    state->steep_pitch_flag |= 0x80;
  state->viewport_center_y = W(-state->camera_angle[X]);
}

/**
 * updateGamePhysics: Run one step of the physics
 *
 * Finds the ground under the wheels, the forces on the car and how it moves.
 * The rotation waits until the car has been put on the track.
 */
void update_game_physics(scrstate_t *state)
{
  calculate_matrices(state);
  calculate_wheel_corners(state);
  update_wheel_heights(state);
  calculate_wheel_mountings(state);
  calculate_local_velocity(state);
  update_wheel_speed(state);
  calculate_gravity(state);
  update_suspension(state);
  if (state->frame_processing_flag)
  {
    calculate_forces(state);
    calculate_steering(state);
    calculate_world_acceleration(state);
    apply_drag(state);
    calculate_angular_acceleration(state);
    integrate(state->rotation_speed, state->angular_acceleration);
    calculate_angular_velocity(state);
  }
  integrate(state->world_speed, state->world_acceleration);
  update_position(state);
}
