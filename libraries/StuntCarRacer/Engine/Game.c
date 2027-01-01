/**
 * Game.c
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
 * The main loop of a race.
 *
 * The original draws in its hidden picture, then swaps, so this does too. Here
 * the host owns the loop: it calls scr_start_race(), then scr_race_picture()
 * until the race is over, then scr_end_race(). It calls scr_race_tick() at
 * each vertical blank.
 */

#include "StuntCarRacer/StuntCarRacer.h"
#include "StuntCarRacer/Engine/Cockpit.h"
#include "StuntCarRacer/Engine/Display.h"
#include "StuntCarRacer/Engine/Input.h"
#include "StuntCarRacer/Engine/Opponent.h"
#include "StuntCarRacer/Engine/Paint.h"
#include "StuntCarRacer/Engine/Panel.h"
#include "StuntCarRacer/Engine/Physics.h"
#include "StuntCarRacer/Engine/Picture.h"
#include "StuntCarRacer/Engine/Position.h"
#include "StuntCarRacer/Engine/Race.h"
#include "StuntCarRacer/Engine/Scene.h"
#include "StuntCarRacer/Engine/State.h"
#include "StuntCarRacer/Engine/Track.h"

/* ----------------------------------------------------------------------- */

#define MESSAGE_PANEL  0x33 /* a graphic */
#define MESSAGE_FIRE   0x3c /* PRESS FIRE */
#define MESSAGE_PAUSED 0x4c
#define NEW_HOLE_TIME  0xff /* MAJOR_IMPACT_COOLDOWN_TIME */

/**
 * Find the screen to show
 *
 * The other screen is the one being drawn.
 *
 * \return 0 or 1.
 */
int scr_shown_screen(const scrstate_t *state)
{
  return state->frame_buffer_toggle ? 1 : 0;
}

/**
 * Find the screen to draw in
 *
 * This is the screen that is not shown.
 *
 * \return Hidden screen.
 */
static u32 *hidden(scrstate_t *state)
{
  return state->screen[!scr_shown_screen(state)];
}

/**
 * swapDisplayBuffers: Exchange the screens
 *
 * Shows the hidden screen and hides the other.
 */
static void swap(scrstate_t *state)
{
  state->frame_buffer_toggle ^= 0x80;
}

/**
 * processGameFrame: Process a frame
 *
 * Moves the camera and the opponent, then draws the picture if this is the
 * last frame before it is due.
 */
static void process_frame(scrstate_t *state)
{
  u32 *screen; /* hidden screen */

  calculate_camera_transform(state);
  update_opponent(state, locate_player(state));
  if (state->frames_to_process)
    return;
  screen = hidden(state);
  build_scene(state);
  paint_scene(state, screen + VIEW_Y * ROW_WORDS + VIEW_X / 8);
  draw_cockpit(state, screen);
  draw_wheel_sprites(state, screen);
}

/**
 * Count a frame
 *
 * Steps the frame counter, which goes down.
 */
static void count_frame(scrstate_t *state)
{
  state->frame_counter = LOW(state->frame_counter - 1);
}

/**
 * initializeGameSystemsAndMainLoop: Put the car on the track
 *
 * Hangs the car above a segment and draws both screens. When this puts the car
 * back during a race, frames_to_process is not 0, so the original too shows
 * the old pictures again.
 *
 * \param[in] segment Segment to put it above.
 */
static void place_car(scrstate_t *state, int segment)
{
  place_player(state, segment);
  update_suspension(state);
  clear_dust(state);
  process_frame(state);
  update_timers(state);
  count_frame(state);
  swap(state);
  update_game_physics(state);
  process_frame(state);
  update_timers(state);
  count_frame(state);
  draw_speed(state);
  swap(state);
  state->frame_processing_flag = 0x80;
  scr_play_sample(state, SCR_SAMPLE_ENGINE);
  update_engine_pitch(state);
}

/**
 * runTrackPreviewScreen: Load the track
 *
 * Loads the chosen track and everything worked out from it. This is the part
 * of the original routine before the preview is drawn.
 */
void scr_prepare_track(scrstate_t *state)
{
  prepare_race(state);
  load_track(state);
  build_segment_grid(state);
  animate_drawbridge(state);
  build_far_points(state);
}

/**
 * runMainGame: Start a race
 *
 * Draws the panel, then puts the opponent and the player at the start.
 */
void scr_start_race(scrstate_t *state)
{
  prepare_race(state);
  draw_panel(state);
  state->opponent_segment_index = state->player_spawn_segment;
  state->opponent_sub_segment_progress =
      0x400 | LOW(state->opponent_sub_segment_progress);
  state->opponent_lateral_position = 0x4c;
  place_opponent(state);
  place_car(state, state->player_spawn_segment);
}

/**
 * mainGameLoop: Run the race until the next picture
 *
 * Processes as many frames as have passed, then draws the picture and shows
 * it.
 *
 * Conv: Starts with what the original does at the end of its loop, because the
 *       time is known only then.
 *
 * \param[in] time Frames since the last picture, at least 1.
 *
 * \return         Non-zero if the race is over.
 */
int scr_race_picture(scrstate_t *state, int time)
{
  int is_over; /* whether the race is over */

  state->frames_since_copperlist_update = time;
  if (car_needs_replacing(state))
    place_car(state, state->last_valid_segment_index);
  count_frame(state);
  for (state->frames_to_process = time - 1; state->frames_to_process >= 0;
       state->frames_to_process--)
  {
    next_random(&state->random); /* readControllerInput */
    process_player_input(state);
    update_game_physics(state);
    update_engine_pitch(state);
    process_frame(state);
  }
  state->frames_to_process = LOW(state->frames_to_process);
  animate_drawbridge(state);
  draw_speed(state);
  update_damage(state);
  update_timers(state);
  draw_distance(state);
  is_over = race_over(state);
  if (is_over)
  {
    draw_placed(hidden(state), MESSAGE_PANEL);
    state->game_message_active_flag = 0x80;
    state->game_message_index       = MESSAGE_FIRE;
    state->game_message_mode        = 4;
    draw_message(state, hidden(state));
    state->engine_pitch_delta = -8;
    state->wheel_speed        = LOW(state->wheel_speed);
    if (state->major_impact_cooldown_timer == NEW_HOLE_TIME &&
        state->hole_rendering_position)
      draw_hole(state, state->hole_rendering_position, 0);
  }
  swap(state);
  return is_over;
}

/**
 * lbC04EF74: Finish a race
 *
 * Keeps what lasts beyond the race. The damage from a race in the league stays
 * until the season ends. A player in a shared league who did not finish gets
 * no lap time.
 */
void scr_end_race(scrstate_t *state)
{
  int slot; /* player's best lap in the recorded times */

  /* The player may leave before the end, and then loses. */
  if (!state->race_completion_state)
    state->race_outcome_flags = 0xc0;
  if (!NEGATIVE(state->selected_track_in_division) ||
      state->additional_player_count)
  {
    if (NEGATIVE(state->selected_track_in_division))
    {
      state->player_hole_positions[state->current_player_id] =
          state->hole_rendering_position;
      slot = TOTALS + state->current_player_id;
      if (state->lap_counter[0] != LAPS)
        state->lap_minutes[slot]        = state->lap_seconds[slot] =
            state->lap_hundredths[slot] = 0;
    }
    state->hole_rendering_position = state->saved_hole_rendering_position;
  }
  state->saved_random_seed1 = state->random.high;
  state->saved_random_seed3 = state->random.low;
}

/**
 * verticalBlank: Do what happens at each vertical blank
 *
 * Runs the timer of the creaking sound, turns the wheels and moves the pitch
 * of the engine.
 */
void scr_race_tick(scrstate_t *state)
{
  int pitch; /* new pitch of the engine */

  if (state->creaking_sound_cooldown_timer)
    state->creaking_sound_cooldown_timer--;
  turn_wheels(state);
  pitch = W(state->engine_pitch_accumulator + state->engine_pitch_delta);
  state->engine_pitch_accumulator = pitch < 0 ? 0 : pitch;
}

/**
 * handlePause: Show that the race is paused
 *
 * Draws the paused message in the screen that is shown, then puts back the
 * message that was there.
 */
void scr_show_pause(scrstate_t *state)
{
  int is_active; /* saved flag of the message */
  int index;     /* saved message */
  int mode;      /* saved length of the message */

  is_active                       = state->game_message_active_flag;
  index                           = state->game_message_index;
  mode                            = state->game_message_mode;
  state->engine_pitch_delta       = 0;
  state->game_message_active_flag = 0x80;
  state->game_message_index       = MESSAGE_PAUSED;
  state->game_message_mode        = 2;
  draw_placed(state->screen[scr_shown_screen(state)], MESSAGE_PANEL);
  draw_message(state, state->screen[scr_shown_screen(state)]);
  state->game_message_active_flag = is_active;
  state->game_message_index       = index;
  state->game_message_mode        = mode;
}
