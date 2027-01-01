/**
 * Input.c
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
 * The player's controls: steering, engine, brakes and boost, and the pitch of
 * the engine.
 *
 * The host puts the controls in input_state_flags. The random numbers are also
 * stepped once each time, as readControllerInput does.
 */

#include "StuntCarRacer/Engine/Display.h"
#include "StuntCarRacer/Engine/Input.h"
#include "StuntCarRacer/Engine/State.h"

/* ----------------------------------------------------------------------- */

#define TOP_SPEED    0x78 /* high byte of the forward velocity */
#define STEER        0x0f
#define BRAKING      0x10
#define IDLE_PITCH   0x0580
#define LOWEST_PITCH 0x00c0
#define REVVING      0x9000 /* the engine's speed while the car hangs */

/**
 * updateBoostFuelDisplay: Burn one unit of boost
 *
 * Takes one from the packed decimal fuel level, unless boost is infinite. The
 * drawing that the original does here is in draw_fuel().
 */
static void use_boost(scrstate_t *state)
{
  int level; /* new fuel level, packed decimal */

  if (state->infinite_boost)
    return;
  level = state->boost_fuel_level - (state->boost_fuel_level & 15 ? 1 : 7);
  state->boost_fuel_level =
      level < state->max_boost_fuel ? level : state->max_boost_fuel;
}

/**
 * updateTurboBoostSystem: Apply the boost
 *
 * Doubles the engine's force while the player boosts with the engine or the
 * brakes on and there is fuel left. Burns fuel each time the consumption timer
 * runs out.
 */
static void update_boost(scrstate_t *state)
{
  state->boost_active_flag = 0;
  if (state->race_active_flag || HIGH(state->track_offset_adjustment))
    return;
  if (!NEGATIVE(state->acceleration_state_flag) &&
      !(state->input_state_flags & (SCR_INPUT_ACCELERATE | SCR_INPUT_BRAKE)))
    return;
  if (!state->boost_fuel_level)
    return;
  if (!NEGATIVE(state->frame_throttle_flag))
  {
    state->fuel_consumption_timer = LOW(state->fuel_consumption_timer - 1);
    if (NEGATIVE(state->fuel_consumption_timer))
    {
      state->fuel_consumption_timer = state->fuel_consumption_rate;
      use_boost(state);
      draw_fuel(state);
    }
  }
  state->boost_active_flag = 0x80;
  state->gas_output_accumulator_value =
      W(state->gas_output_accumulator_value * 2);
}

/**
 * processPlayerInput: Turn the controls into steering and force
 *
 * Sets the direction of the steering and the force of the engine or the
 * brakes, then applies the boost. The engine gives no force at top speed.
 * Before the start and while the car hangs, the controls do nothing.
 *
 * Conv: Starts after the original's call to readControllerInput, which is the
 *       host's work.
 */
void process_player_input(scrstate_t *state)
{
  int steering; /* steering to apply, 0 if none */
  int force;    /* force of the engine, negative to brake */
  int pedals;   /* accelerate and brake controls */

  steering = state->wheel_movement_active;
  if (steering)
    steering = state->race_start_timer;
  if (state->wheel_movement_active && !steering)
  {
    steering = state->input_state_flags & (SCR_INPUT_LEFT | SCR_INPUT_RIGHT);
    if (steering)
      steering = steering == SCR_INPUT_LEFT ? LOW(-STEER) : STEER;
  }
  state->steering_input_direction = steering;
  state->race_active_flag =
      ~state->input_state_flags & SCR_INPUT_BOOST; /* 0 while boosting */

  force = 0;
  if (HIGH(state->car_local_velocity[Z]) >= 0x80 ||
      HIGH(state->car_local_velocity[Z]) < TOP_SPEED)
  {
    pedals =
        state->input_state_flags & (SCR_INPUT_ACCELERATE | SCR_INPUT_BRAKE);
    if (!state->race_start_timer && !HIGH(state->track_offset_adjustment))
    {
      /* The engine keeps pulling until the player brakes. */
      if (pedals == SCR_INPUT_ACCELERATE ||
          (!pedals && NEGATIVE(state->acceleration_state_flag)))
      {
        force = W(state->gas_input_accumulator_value << 8 |
                  state->gas_input_intensity_value);
        state->acceleration_state_flag = 0x80;
      }
      else if (pedals)
      {
        force                          = W(0xff00 | BRAKING);
        state->acceleration_state_flag = 0;
      }
    }
  }
  state->gas_output_accumulator_value = force;
  update_boost(state);
}

/**
 * updateEngineAudioPitch: Choose the change of engine pitch
 *
 * Moves the pitch towards one that suits the speed of the car, or the
 * accelerator while the car hangs. Also steps the random numbers once.
 */
void update_engine_pitch(scrstate_t *state)
{
  int target; /* pitch to approach */
  int delta;  /* change of pitch each tick */
  int fall;   /* fastest permitted fall in pitch */

  if (state->wheel_movement_active)
    target = absolute(state->car_local_velocity[Z] & ~15);
  else
    target = state->input_state_flags & (SCR_INPUT_ACCELERATE | SCR_INPUT_BRAKE)
                 ? REVVING
                 : 0;
  target = ((target + IDLE_PITCH) & 0xffff) >> 3;
  delta  = 2;
  if (state->engine_pitch_accumulator >= LOWEST_PITCH)
    delta = (target - state->engine_pitch_accumulator) >> 3;
  fall = state->wheel_movement_active ? -0x100 : -0x20;
  if (delta > 0x100)
    delta = 0x100;
  if (delta < fall)
    delta = fall;
  state->engine_pitch_delta = delta;
  next_random(&state->random);
}
