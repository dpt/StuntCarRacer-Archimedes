/**
 * Race.c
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
 * Damage, lap times and the end of a race.
 *
 * Times are packed decimal: minutes, seconds and hundredths, each in an array
 * with one entry for each of the slots in Race.h.
 *
 * The serial link is left out.
 */

#include "StuntCarRacer/Engine/Race.h"
#include "StuntCarRacer/Engine/Display.h"
#include "StuntCarRacer/Engine/Physics.h"
#include "StuntCarRacer/Engine/State.h"
#include "StuntCarRacer/Engine/Track.h"

/* ----------------------------------------------------------------------- */

#define TIMESTEP        39   /* added to a byte: each carry is a clock tick */
#define TICK            0x14 /* hundredths of a second, for each 50th */
#define IMPACT_COOLDOWN 0xff
#define CREAK_COOLDOWN  17
#define HOLE_VELOCITY   0x1400
#define MOST_DAMAGE     0xf0
#define BAR_LEFT        40 /* x of the damage bar */
#define LAP_TIME_SHOWN  (27 * 6)
#define LEAGUE_VALUES   0x1176c /* playerContextConfiguration */

enum
{
  MESSAGE_WRECKED  = 0,
  MESSAGE_WON      = 0x08,
  MESSAGE_LOST     = 0x1c,
  MESSAGE_FINISHED = 0x54
};

/**
 * Set the message to show
 *
 * draw_message() draws it with each picture until another takes its place.
 *
 * \param[in] message Offset in the table of messages.
 * \param[in] mode    Length of the message, in groups of three characters.
 */
static void show_message(scrstate_t *state, int message, int mode)
{
  state->game_message_active_flag = 0x80;
  state->game_message_index       = message;
  state->game_message_mode        = mode;
}

/**
 * initiateCarWreck: Wreck the car
 *
 * Disables the car, shows the message and starts the countdown to the end of
 * the race. Does nothing if the countdown is already running.
 */
static void wreck_car(scrstate_t *state)
{
  if (state->blink_countdown_timer)
    return;
  state->track_offset_adjustment =
      (state->track_offset_adjustment & ~0xff00) | 0x0200;
  state->wheel_base_height     = 0x92;
  state->blink_countdown_timer = 60;
  show_message(state, MESSAGE_WRECKED, 2);
}

/**
 * Choose the next row of the crack
 *
 * The crack wanders up and down at random as it grows, but keeps near the
 * middle rows.
 *
 * \param[in] row Row of the last piece.
 *
 * \return        Row of the next piece.
 */
static int next_crack_row(scrstate_t *state, int row)
{
  int bits; /* random bits */

  bits = next_random(&state->random);
  if (!(bits & 1))
    return row;
  if (bits & 2)
  {
    if (row < 5)
      return row + 1;
    return bits & 4 ? row : row - 1;
  }
  if (row >= 3)
    return row - 1;
  return bits & 4 ? row : row + 1;
}

/**
 * updateDamageBarHUD: Show new damage
 *
 * Lengthens the crack until it shows all of the damage. A hole adds to the
 * damage where the crack crosses it. The car is wrecked when the crack reaches
 * the end of the bar.
 */
static void grow_crack(scrstate_t *state)
{
  int row;    /* row of the next piece */
  int colour; /* colour of its highlight */
  int x;      /* place of the piece on the screen */

  while (state->target_damage_level > state->accumulated_car_damage)
  {
    state->accumulated_car_damage++;
    row = state->damage_bar_vertical_offset;
    if (!(state->accumulated_car_damage & 1))
      row = next_crack_row(state, row);
    colour = row > state->damage_bar_vertical_offset ? 0x0c : 0x0b;
    state->damage_bar_vertical_offset = row;
    if (state->accumulated_car_damage >= MOST_DAMAGE)
    {
      state->accumulated_car_damage--;
      wreck_car(state);
      return;
    }
    x = BAR_LEFT + state->accumulated_car_damage;
    if (damage_bar_solid(state, x, row & 7))
    {
      draw_crack(state, x, row & 7, colour);
      continue;
    }
    /* A hole: the crack crosses it, which adds to the damage. */
    state->target_damage_level = LOW(state->target_damage_level + 1);
    if (!state->target_damage_level)
    {
      wreck_car(state);
      return;
    }
    state->accumulated_force[0]     = state->accumulated_force[1] =
        state->accumulated_force[2] = state->target_damage_level;
  }
}

/**
 * Play the sound of the car creaking
 *
 * Plays it at a volume that suits the impact, unless it was played a moment
 * ago.
 */
static void creak(scrstate_t *state)
{
  int volume; /* volume of the sample */

  if (state->creaking_sound_cooldown_timer)
    return;
  volume = HIGH(state->max_compression_velocity);
  if (volume < 7)
    volume = 7;
  volume                               = LOW(volume << 2);
  state->audio_sample4_volume          = volume < 0x40 ? volume : 0x40;
  state->creaking_sound_cooldown_timer = CREAK_COOLDOWN;
  scr_play_sample(state, SCR_SAMPLE_CREAK);
}

/**
 * updateDamageAndTimers: Apply the damage since the last picture
 *
 * Averages the force on the wheels to get the damage. A hard enough impact
 * makes a hole, then no more holes are made for a while. Call this once for
 * each picture, after the steps of the simulation.
 */
void update_damage(scrstate_t *state)
{
  int timer; /* time until there can be another hole */

  if (state->damage_accumulation_active)
  {
    state->target_damage_level =
        (((state->accumulated_force[0] + state->accumulated_force[1]) >> 1) +
         state->accumulated_force[2]) >>
        1;
    grow_crack(state);
  }
  timer = state->major_impact_cooldown_timer;
  if (timer)
  {
    state->major_impact_cooldown_timer =
        timer > state->frames_since_copperlist_update
            ? timer - state->frames_since_copperlist_update
            : 0;
    if (timer == IMPACT_COOLDOWN)
      draw_hole(state, state->hole_rendering_position, 0);
    else if (!state->damage_accumulation_active)
      return;
    creak(state);
  }
  else
  {
    if (!state->damage_accumulation_active)
      return;
    if (state->max_compression_velocity >= HOLE_VELOCITY &&
        state->hole_rendering_position)
    {
      state->hole_rendering_position--;
      draw_hole(state, state->hole_rendering_position, 1);
      state->major_impact_cooldown_timer = IMPACT_COOLDOWN;
      scr_play_sample(state, SCR_SAMPLE_HOLE);
    }
    else
    {
      creak(state);
    }
  }
  state->damage_accumulation_active = 0;
}

/**
 * Add two packed decimal bytes
 *
 * The carry goes in and out, as with ABCD.
 *
 * \param[in]     a     First byte.
 * \param[in]     b     Second byte.
 * \param[in,out] carry Carry, 0 or 1.
 *
 * \return              Packed decimal sum.
 */
static int add_decimal(int a, int b, int *carry)
{
  int sum; /* sum before the last correction */

  sum = (a & 15) + (b & 15) + *carry;
  if (sum > 9)
    sum += 6;
  sum    += (a & 0xf0) + (b & 0xf0);
  *carry  = sum > 0x9f;
  return LOW(*carry ? sum + 0x60 : sum);
}

/**
 * compareAndCopyPlayerStats: Copy a time if it is faster
 *
 * Compares the minutes, then the seconds, then the hundredths.
 *
 * \param[in] from Slot of the new time.
 * \param[in] to   Slot of the time to beat.
 *
 * \return         1 if the new time is faster, or 0.
 */
static int keep_faster(scrstate_t *state, int from, int to)
{
  int difference; /* new time less the old, in the first units that differ */

  difference = state->lap_minutes[from] - state->lap_minutes[to];
  if (!difference)
    difference = state->lap_seconds[from] - state->lap_seconds[to];
  if (!difference)
    difference = state->lap_hundredths[from] - state->lap_hundredths[to];
  if (difference >= 0)
    return 0;
  state->lap_minutes[to]    = state->lap_minutes[from];
  state->lap_seconds[to]    = state->lap_seconds[from];
  state->lap_hundredths[to] = state->lap_hundredths[from];
  return 1;
}

/**
 * addLapTimesBCD: Add a lap time to a total
 *
 * Adds the hundredths, seconds and minutes with the carries between them.
 *
 * \param[in] from Slot of the lap time.
 * \param[in] to   Slot of the total.
 */
static void add_time(scrstate_t *state, int from, int to)
{
  int carry;   /* carry to the next units */
  int seconds; /* seconds of the total */

  carry                     = 0;
  state->lap_hundredths[to] = add_decimal(
      state->lap_hundredths[from], state->lap_hundredths[to], &carry);
  seconds =
      add_decimal(state->lap_seconds[from], state->lap_seconds[to], &carry);
  if (carry || seconds >= 0x60)
  {
    seconds += carry ? 0x40 : -0x60;
    carry    = 1;
  }
  state->lap_seconds[to] = seconds;
  state->lap_minutes[to] =
      add_decimal(state->lap_minutes[from], state->lap_minutes[to], &carry);
}

/**
 * copyPlayerNameToMenu: Copy the player's name to a record
 *
 * Copies the name of the current player.
 *
 * \param[out] to Name in the record, 12 characters.
 */
static void copy_name(scrstate_t *state, int *to)
{
  int i; /* character */

  for (i = 0; i < 12; i++)
    to[i] = state->player_names[state->current_player_id * 16 + i];
}

/**
 * updateRaceRecords: Update the records
 *
 * Checks the lap that the player has just finished against the best laps, adds
 * it to the player's total, then checks that too if this was the last lap.
 */
static void update_records(scrstate_t *state)
{
  int total; /* slot of the player's total */

  if (keep_faster(state, PLAYER, BEST_LAP))
    state->best_lap_record_holder = state->current_player_id;
  if (keep_faster(state, PLAYER, LAP_RECORD))
  {
    copy_name(state, state->lap_record_name);
    state->display_flags |= 0x41;
  }
  keep_faster(state, PLAYER, state->current_player_id);
  total = state->current_player_id + TOTALS;
  add_time(state, PLAYER, total);
  if (state->lap_counter[PLAYER] != LAPS)
    return;
  if (keep_faster(state, total, BEST_RACE))
    state->best_race_record_holder = state->current_player_id;
  if (keep_faster(state, total, RACE_RECORD))
  {
    copy_name(state, state->race_record_name);
    state->display_flags |= 0x81;
  }
}

/**
 * incrementLapTimeBCD: Add to the time of a lap
 *
 * Adds hundredths and carries into the seconds and minutes, which stop at 9.
 * Draws the player's time when the seconds change.
 *
 * \param[in] car        PLAYER or OPPONENT.
 * \param[in] hundredths Packed decimal time to add.
 */
static void add_to_lap(scrstate_t *state, int car, int hundredths)
{
  int carry;   /* carry to the next units */
  int minutes; /* new minutes */

  carry = 0;
  state->lap_hundredths[car] =
      add_decimal(state->lap_hundredths[car], hundredths, &carry);
  if (!carry)
    return;
  state->lap_seconds[car] = add_decimal(state->lap_seconds[car], 0, &carry);
  if (state->lap_seconds[car] >= 0x60)
  {
    state->lap_seconds[car] = 0;
    carry                   = 1;
    minutes                 = add_decimal(state->lap_minutes[car], 0, &carry);
    if (minutes < 10)
      state->lap_minutes[car] = minutes;
  }
  if (car == PLAYER && !state->lap_time_display_duration &&
      state->lap_counter[PLAYER])
    draw_lap_time(state, PLAYER, 2, 0);
}

/**
 * updateLapTimer: Run the lap timer of a car
 *
 * Adds the time since the last picture, in 50ths of a second, if the clock has
 * ticked.
 *
 * \param[in] car PLAYER or OPPONENT.
 */
static void update_lap_timer(scrstate_t *state, int car)
{
  int time;  /* packed decimal hundredths */
  int carry; /* not used */
  int i;     /* 50ths of a second */

  if (state->frame_throttle_flag)
    return;
  time  = TICK;
  carry = 0;
  for (i = 1; i < state->frames_since_copperlist_update; i++)
    time = add_decimal(time, TICK, &carry);
  add_to_lap(state, car, time);
}

/**
 * updateOpponentLapTime: Add a part of a step to a lap
 *
 * Adds hundredths for the part of a step that the car is past the line.
 *
 * \param[in] car PLAYER or OPPONENT.
 */
static void add_part_of_step(scrstate_t *state, int car)
{
  int progress; /* distance along the segment */
  int time;     /* hundredths of a second */

  progress = car == PLAYER ? state->track_progression_byte
                           : state->opponent_sub_segment_progress;
  if (HIGH(progress))
    return;
  time = (LOW(progress) ^ 0xff) * 13 >> 8;
  add_to_lap(state, car, time < 10 ? time : time + 6);
}

/**
 * handleLapCompletionTiming: Show the fastest lap
 *
 * Draws the fastest lap in the lower row, with the icon of the car which made
 * it.
 */
static void show_fastest_lap(scrstate_t *state)
{
  draw_icon(state,
            state->race_winner_bits ? ICON_LAP_OPPONENT : ICON_LAP_PLAYER);
  draw_lap_time(state, FASTEST_LAP, 3, 1);
}

/**
 * checkLapCompletion: Check whether a car has finished a lap
 *
 * A car has to pass the finish line segment before the line can count again.
 * Counts the lap, updates the records and shows the time. The first crossing
 * only starts the clock.
 *
 * \param[in] car PLAYER or OPPONENT.
 */
static void check_lap(scrstate_t *state, int car)
{
  int segment; /* segment the car is on */

  if (car == PLAYER && state->off_track_state_flags & 0x40)
    return;
  segment = car == PLAYER ? state->player_segment_index
                          : state->opponent_segment_index;
  if (NEGATIVE(state->lap_crossing_detection_flag[car]))
  {
    if (segment == state->finish_line_segment_index)
      state->lap_crossing_detection_flag[car] = 0;
    return;
  }
  if (segment != state->lap_line_segment)
    return;
  state->lap_crossing_detection_flag[car] = 0x80;
  state->lap_counter[car]                 = LOW(state->lap_counter[car] + 1);
  if (state->lap_counter[car] != 1)
    add_part_of_step(state, car);
  if (car == PLAYER)
  {
    if (state->lap_counter[PLAYER] != 1)
    {
      update_records(state);
      state->lap_time_display_duration = LAP_TIME_SHOWN;
      draw_lap_time(state, PLAYER, 2, 1);
    }
    draw_lap_number(state, state->lap_counter[PLAYER]);
  }
  if (state->lap_counter[car] != 1 && keep_faster(state, car, FASTEST_LAP))
  {
    state->race_winner_bits = car == PLAYER ? 0 : 0x40;
    if (state->race_winner_bits)
    {
      state->lap_time_display_duration = 0;
      show_fastest_lap(state);
    }
  }
  state->lap_minutes[car]        = state->lap_seconds[car] =
      state->lap_hundredths[car] = 0;
}

/**
 * checkForTieCondition: Find who leads
 *
 * Compares the laps, then the segments past the line, then the distance
 * between the cars. An exact tie goes to the opponent.
 *
 * \return Non-zero if the opponent leads.
 */
int opponent_leads(scrstate_t *state)
{
  int lead;     /* lead of the opponent, in the units compared */
  int player;   /* player's segments past the line */
  int opponent; /* opponent's segments past the line */

  lead = (s8)(state->lap_counter[OPPONENT] - state->lap_counter[PLAYER]);
  if (lead)
    return lead > 0;
  player = state->player_segment_index - state->lap_line_segment;
  if (player < 0)
    player += state->num_track_segments;
  opponent = state->opponent_segment_index - state->lap_line_segment;
  if (opponent < 0)
    opponent += state->num_track_segments;
  lead = (s8)(opponent - player);
  if (lead)
    return lead > 0;
  return state->player_distance_difference >= 0;
}

/**
 * checkRaceCompletion: Check whether a car has finished the race
 *
 * Settles the race when the first car has done all of its laps, shows the
 * message and starts the countdown.
 */
static void check_race(scrstate_t *state)
{
  int car;     /* PLAYER or OPPONENT */
  int message; /* message to show */

  for (car = OPPONENT; car >= PLAYER; car--)
  {
    if (!state->race_completion_state &&
        state->lap_counter[car] == state->max_laps_for_race)
    {
      state->race_completion_state = state->max_laps_for_race;
      if (!state->blink_countdown_timer)
        state->blink_countdown_timer = 44;
      if (opponent_leads(state))
      {
        draw_icon(state, ICON_LEADER_OPPONENT);
        state->race_outcome_flags = 0x80;
        message                   = MESSAGE_LOST;
      }
      else
      {
        draw_icon(state, ICON_LEADER_PLAYER);
        message = NEGATIVE(state->selected_track_in_division)
                      ? MESSAGE_WON
                      : MESSAGE_FINISHED;
      }
      show_message(state, message, 4);
    }
    state->race_outcome_flags =
        (state->race_outcome_flags & 0xbf) | state->race_winner_bits;
  }
}

/**
 * updateBlinkCountdownTimer: Run the countdown to the end
 *
 * Counts from a wreck or a finish to the end of the race, and makes the
 * message blink. Waits near the end for the car to come down.
 */
static void update_countdown(scrstate_t *state)
{
  if (!state->blink_countdown_timer)
    return;
  if (!NEGATIVE(state->blink_countdown_timer))
  {
    state->blink_flag = state->blink_countdown_timer >> 2 & 1;
    /* Wait near the end for the car to come down. */
    if (!state->race_start_timer && !state->wheel_movement_active &&
        state->blink_countdown_timer < 6)
      return;
    if (NEGATIVE(state->frame_throttle_flag))
      return;
    state->blink_countdown_timer--;
    if (state->blink_countdown_timer)
      return;
  }
  state->frame_buffer_sync_mask = 0x80;
  state->blink_countdown_timer  = 0x80;
}

/**
 * updateFrameThrottlingAndTimers: Run all the timers
 *
 * Ticks the clock, then runs the lap timers, checks the laps and the race and
 * runs the countdown. Call this once for each picture, after the steps of the
 * simulation. The time since the last picture is in
 * frames_since_copperlist_update.
 */
void update_timers(scrstate_t *state)
{
  state->frame_throttle_accumulator += TIMESTEP;
  state->frame_throttle_flag =
      state->frame_throttle_accumulator > 0xff ? 0 : 0xff;
  state->frame_throttle_accumulator = LOW(state->frame_throttle_accumulator);
  if (state->lap_time_display_duration > state->frames_since_copperlist_update)
  {
    state->lap_time_display_duration -= state->frames_since_copperlist_update;
  }
  else if (state->lap_time_display_duration)
  {
    state->lap_time_display_duration = 0;
    show_fastest_lap(state);
  }
  if (NEGATIVE(state->selected_track_in_division))
  {
    update_lap_timer(state, OPPONENT);
    check_lap(state, OPPONENT);
  }
  update_lap_timer(state, PLAYER);
  check_lap(state, PLAYER);
  check_race(state);
  if (NEGATIVE(state->race_completion_check_flag))
    update_countdown(state);
  update_countdown(state);
}

/**
 * lbC04EE34: Check whether the race is over
 *
 * It is over once the countdown has ended, no lap time is being shown and the
 * car is not in the air. The player loses if nobody finished. This is the
 * first part of the main loop's checks, up to that label.
 *
 * \return Non-zero if the race is over.
 */
int race_over(scrstate_t *state)
{
  if (!NEGATIVE(state->frame_buffer_sync_mask & state->frame_buffer_toggle) ||
      state->lap_time_display_duration)
    return 0;
  if (!state->race_start_timer && !state->wheel_movement_active)
    return 0;
  state->frame_processing_flag = 0;
  if (!state->race_completion_state)
  {
    draw_icon(state, ICON_LAP_OPPONENT);
    state->race_outcome_flags = 0xc0;
  }
  return 1;
}

/**
 * continueGameLoop: Check whether to put the car back
 *
 * Looks for a car that has come off the track and landed, and waits for a
 * while. The caller puts it back at last_valid_segment_index.
 *
 * \return Non-zero if the car has to go back.
 */
int car_needs_replacing(scrstate_t *state)
{
  int height; /* height of the car */
  int timer;  /* time left to wait */

  if (state->race_start_timer || !NEGATIVE(state->off_track_state_flags) ||
      !state->wheel_movement_active)
    return 0;
  height = HIGH(state->car_height_position);
  if (NEGATIVE(height) || height < 2)
    state->race_completion_check_flag = state->off_track_state_flags;
  timer = LOW(state->restart_timer_countdown -
              state->frames_since_copperlist_update);
  if (!NEGATIVE(timer))
  {
    state->restart_timer_countdown = timer;
    return 0;
  }
  return !state->blink_countdown_timer;
}

/**
 * Convert to packed decimal
 *
 * Keeps only the last two digits.
 *
 * \param[in] v Number.
 *
 * \return      Packed decimal byte.
 */
static int to_decimal(int v)
{
  return v / 10 % 10 << 4 | v % 10;
}

/**
 * loadPlayerConfiguration: Clear the state for a race
 *
 * Clears the variables of a race, then sets those which depend on the league
 * and the track. Afterwards, place the opponent and the player.
 *
 * Conv: The original also sets up the hardware and the line buffer here.
 */
void prepare_race(scrstate_t *state)
{
  int       i; /* index of the entry to set */
  const u8 *p; /* values for the league */

  /* From playerContextValues up to segmentProcessedFlags. */
#define CLEAR(kind, name, offset, count)                                       \
  if (offset >= 0x0d3f8 && offset < 0x0d6d0)                                   \
    for (i = 0; i < count; i++)                                                \
      ((int *)&state->name)[i] = 0;
  STATE(CLEAR)

  p = game_data + LEAGUE_VALUES + state->current_player_context;
  state->gas_input_intensity_value   = p[2];
  state->gas_input_accumulator_value = p[3];
  state->ai_base_speed_high          = p[4];
  state->ai_base_speed_low           = p[5];
  state->fuel_consumption_rate       = p[6];
  state->track_width_multiplier      = p[9];
  state->previous_speed_bar_length   = 0x7f;
  state->wheel_base_height           = 0xba;
  for (i = 0; i < 3; i++)
    state->lap_minutes[i] = 9;
  i                     = TOTALS + state->current_player_id;
  state->lap_minutes[i] = state->lap_seconds[i] = state->lap_hundredths[i] = 0;
  clear_segment_flags(state);
  calculate_matrices(state);
  state->viewport_center_y = 0x400;
  state->max_laps_for_race = LAPS;
  state->random.high       = (state->saved_random_seed1 & ~0xffu) | 0x3b;
  state->random.low        = state->saved_random_seed3;
  state->boost_fuel_level = state->max_boost_fuel = to_decimal(
      state->track_metadata_buffer[state->current_player_context ? 3 : 2]);
  state->saved_hole_rendering_position = state->hole_rendering_position;
}
