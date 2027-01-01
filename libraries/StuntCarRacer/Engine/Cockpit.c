/**
 * Cockpit.c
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
 * What is drawn over the view: dust, sparks, the chains, the front of the car,
 * its wheels and the messages.
 *
 * The sparks and dust use the game's random numbers, so they are part of what
 * a replay has to repeat.
 */

#include "StuntCarRacer/Engine/Cockpit.h"
#include "StuntCarRacer/Engine/Maths.h"
#include "StuntCarRacer/Engine/Physics.h"
#include "StuntCarRacer/Engine/Picture.h"
#include "StuntCarRacer/Engine/Scene.h"
#include "StuntCarRacer/Engine/State.h"

/* ----------------------------------------------------------------------- */

#define DUST_OFFSETS  0x5289c /* dustCloudOffsetTable */
#define DUST_SEQUENCE 0x528ac /* dustCloudAnimSequence */
#define MESSAGES      0x4ff5c /* gameMessageTable */
#define SINE_TABLE    0x0e342

#define RIGHT_WHEEL   0x00 /* graphics, three of each */
#define LEFT_WHEEL    0x03
#define ENGINE        0x0a
#define LEFT_EXHAUST  0x0b
#define RIGHT_EXHAUST 0x0c
#define LEFT_TOP      0x0d
#define RIGHT_TOP     0x0e
#define CHAINS        0x13 /* two links on the left, two on the right */
#define FIRST_DUST    0x1d
#define WHEEL_SPRITES 0x25
#define HIGH_WHEEL    0x7e /* above this, a wheel has another sprite */

#define PARTICLES    32
#define NO_PARTICLE  0xd2
#define MESSAGE_FIRE 0x3c /* PRESS FIRE */

#define SPARK     3
#define SPARK_TIP 15

/* ----------------------------------------------------------------------- */

/**
 * Remove all the dust and sparks
 *
 * Puts every particle below the view.
 */
void clear_dust(scrstate_t *state)
{
  int i; /* particle index */

  for (i = 0; i < PARTICLES; i++)
    state->debris_particle_y_positions[i] = 0xd4;
}

/**
 * Set one pixel of the view
 *
 * Replaces the pixel whatever was there before.
 *
 * \param[in,out] view   Top left of the view in the screen.
 * \param[in]     x      Horizontal place in the view.
 * \param[in]     y      Vertical place in the view.
 * \param[in]     colour Colour, 0 to 15.
 */
static void plot(u32 *view, int x, int y, int colour)
{
  u32 *p; /* word which holds the pixel */

  p   = view + y * ROW_WORDS + (x >> 3);
  *p ^= (*p ^ colour * 0x11111111u) & 0xfu << (x & 7) * 4;
}

/**
 * renderDustCloud: Draw a cloud of dust
 *
 * Chooses one of the clouds from the particle's number and the frame counter,
 * then draws it centred on the particle and cut off at the bottom of the view.
 *
 * \param[in,out] screen Screen to draw in.
 * \param[in]     i      Particle index.
 * \param[in]     x      Horizontal place in the view.
 * \param[in]     y      Vertical place in the view.
 */
static void draw_dust(scrstate_t *state, u32 *screen, int i, int x, int y)
{
  int cloud; /* which of the clouds to draw */
  int rows;  /* rows which are in the view */

  cloud = game_data[DUST_SEQUENCE + ((i + state->frame_counter) & 15)];
  x     = W(x - game_data[DUST_OFFSETS + cloud * 2 + 1] + VIEW_X);
  if (x < 0 || x >= 0xfe)
    return;
  rows = graphic_rows(FIRST_DUST + cloud);
  if (rows > VIEW_HEIGHT - y)
    rows = VIEW_HEIGHT - y;
  draw_graphic(screen, FIRST_DUST + cloud, x, y + VIEW_Y, rows);
}

/**
 * validateAndRenderParticle: Draw a particle
 *
 * Draws dust when the car is off the track and a spark when it is on it.
 * Removes the particle if it has left the view.
 *
 * \param[in,out] screen Screen to draw in.
 * \param[in]     i      Particle index.
 *
 * \return               1 if it was drawn, or 0 if it was removed.
 */
static int draw_particle(scrstate_t *state, u32 *screen, int i)
{
  int  x;    /* horizontal place in the view */
  int  y;    /* vertical place in the view */
  u32 *view; /* top left of the view */
  int  next; /* pixel beside x */

  x = state->debris_particle_x_positions[i];
  y = state->debris_particle_y_positions[i];
  if (y < 1 || y >= VIEW_HEIGHT ||
      x >= (NEGATIVE(state->off_track_state_flags) ? VIEW_WIDTH
                                                   : VIEW_WIDTH - 2))
  {
    state->debris_particle_y_positions[i] = NO_PARTICLE;
    return 0;
  }
  if (NEGATIVE(state->off_track_state_flags))
  {
    draw_dust(state, screen, i, x, y);
    return 1;
  }
  view = screen + VIEW_Y * ROW_WORDS + VIEW_X / 8;
  next =
      (x & ~15) | ((x + 1) & 15); /* the original stays in the same 16 pixels */
  plot(view, x, y, SPARK);
  plot(view, next, y, SPARK);
  plot(view, x, y - 1, SPARK);
  plot(view, next, y - 1, SPARK_TIP);
  return 1;
}

/**
 * setParticleCountAndPlayGrindSound: Scrape the car
 *
 * Plays the sound of scraping at intervals, moves and draws the particles,
 * then starts new ones in place of those which have gone.
 *
 * \param[in,out] screen    Screen to draw in.
 * \param[in]     sample    Sample to play.
 * \param[in]     particles Number of particles.
 * \param[in]     impact    Speed of the impact, which throws them up.
 */
static void scrape(
    scrstate_t *state, u32 *screen, int sample, int particles, int impact)
{
  int i;  /* particle index */
  int up; /* upwards speed of a new particle */
  int x;  /* horizontal place of a new particle */

  if (!state->wheel_movement_active)
  {
    clear_dust(state);
    return;
  }
  if (!state->grind_sound_cooldown_timer)
    scr_play_sample(state, sample);
  if (++state->grind_sound_cooldown_timer > FRAMERATE_MULTIPLIER)
    state->grind_sound_cooldown_timer = 0;

  for (i = particles - 1; i >= 0; i--)
  {
    if (!draw_particle(state, screen, i))
      continue;
    state->debris_particle_y_velocities[i] =
        W(state->debris_particle_y_velocities[i] + 1);
    state->debris_particle_y_positions[i] =
        (state->debris_particle_y_positions[i] +
         state->debris_particle_y_velocities[i]) &
        0xffff;
    state->debris_particle_x_positions[i] =
        (state->debris_particle_x_positions[i] +
         state->debris_particle_x_velocities[i]) &
        0xffff;
  }
  for (i = particles - 1; i >= 0; i--)
  {
    if (state->debris_particle_y_positions[i] < VIEW_HEIGHT)
      continue;
    up  = next_random(&state->random) & 7;
    up += impact >> (NEGATIVE(state->off_track_state_flags) ? 2 : 3);
    state->debris_particle_y_velocities[i] = ~up;
    if (NEGATIVE(state->off_track_state_flags))
    {
      x = next_random(&state->random) & 0xff;
      state->debris_particle_y_positions[i] =
          (next_random(&state->random) & 7) + 0x76;
    }
    else
    {
      x = (next_random(&state->random) & 0x7f) + 0x40;
      state->debris_particle_y_positions[i] =
          (next_random(&state->random) & 7) + 0x77;
    }
    state->debris_particle_x_positions[i]  = x;
    state->debris_particle_x_velocities[i] = (x - 0x80) >> 4;
    draw_particle(state, screen, i);
  }
}

/**
 * handleGroundCollision: Scrape the ground
 *
 * Raises dust and plays the sound of the ground at a random pitch. This is for
 * a car off the track.
 *
 * \param[in,out] screen Screen to draw in.
 */
static void scrape_ground(scrstate_t *state, u32 *screen)
{
  int impact; /* speed of the car, limited */

  impact = HIGH(state->car_speed_magnitude);
  if (impact > 0x10 && impact < 0x80)
    impact = 0x10;
  state->sample_ground_collision_period =
      (next_random(&state->random) & 0x1c) + 0x1c2;
  scrape(state, screen, SCR_SAMPLE_GROUND, 16, impact);
}

/**
 * handleEdgeCollision: Scrape the track
 *
 * Makes sparks while a wheel has bottomed out or the car is over the edge of
 * the track, with a pitch that rises with the speed.
 *
 * \param[in,out] screen Screen to draw in.
 */
static void scrape_edge(scrstate_t *state, u32 *screen)
{
  int impact; /* speed of the car, limited */
  int v;      /* half of the impact, for the pitch */

  impact = HIGH(state->car_speed_magnitude);
  if ((!state->wheel_bounce_phase_accumulator &&
       !HIGH(state->track_offset_adjustment)) ||
      NEGATIVE(state->off_track_state_flags) || impact < 1 || impact >= 0x80)
  {
    if (!NEGATIVE(state->off_track_state_flags))
      state->grind_sound_cooldown_timer = 0;
    return;
  }
  if (impact > 0x32)
    impact = 0x32;
  next_random(&state->random); /* not used, but it moves the others on */
  v = impact >> 1;
  if (v > 0x1f)
    v = 0x1f;
  state->sample_grind_period = (v ^ 0x1f) * 4 + 0xaa;
  scrape(state, screen, SCR_SAMPLE_EDGE, PARTICLES, impact);
}

/* ----------------------------------------------------------------------- */

/**
 * updateChainAnimation: Draw the chains
 *
 * Draws the chains that held the car before the start. Once the car is
 * released they go up, faster and faster, until they are out of sight.
 *
 * \param[in,out] screen Screen to draw in.
 */
static void draw_chains(scrstate_t *state, u32 *screen)
{
  int y; /* top of a pair of links */

  if (!state->race_start_timer)
  {
    if (state->chain_vertical_position <= 0x60)
      return;
    state->chain_vertical_position =
        LOW(state->chain_vertical_position - state->chain_lift_velocity);
    state->chain_lift_velocity =
        LOW(state->chain_lift_velocity + 8 / FRAMERATE_MULTIPLIER);
  }
  for (y = state->chain_vertical_position - 0x30; y + 8 >= VIEW_Y; y -= 16)
  {
    draw_graphic(screen, CHAINS + 1, 64, y + 8, 8);
    draw_graphic(screen, CHAINS + 3, 240, y + 8, 8);
    if (y < VIEW_Y)
      return;
    draw_graphic(screen, CHAINS, 64, y, 8);
    draw_graphic(screen, CHAINS + 2, 240, y, 8);
  }
}

/**
 * updateWheelSuspensionPosition: Place the front wheels
 *
 * Finds the height of each front wheel on the screen from its suspension. A
 * wheel which bounces is put at its lowest place.
 */
void update_suspension(scrstate_t *state)
{
  int       i; /* wheel, 0 left and 1 right */
  int       v; /* suspension, then height on the screen */
  const u8 *p; /* entry in the sine table */

  for (i = 0; i < 2; i++)
  {
    v = W(state->clamped_suspension[i] + 0x100);
    if (v < 0)
      v = 0;
    if (v > 0x7ff)
      v = 0x7ff;
    p = game_data + SINE_TABLE + (LOW(~(v >> 3))) * 2;
    v = LOW(state->wheel_base_height + LOW(~(p[0] >> 3)));
    state->wheel_bounce_phase_accumulator <<= 1;
    if (state->wheel_bounce_phase_accumulator & 0x100 || v > 0xb9)
      v = 0xb9;
    state->wheel_bounce_phase_accumulator =
        LOW(state->wheel_bounce_phase_accumulator);
    if (v < 0x97)
      v = 0x97;
    v -= 0x32;
    if (i == 0)
      state->left_wheel_height = v;
    else
      state->right_wheel_height = v;
  }
}

/**
 * Draw a front wheel
 *
 * Draws only as far down as the wheels can be seen.
 *
 * \param[in,out] screen Screen to draw in.
 * \param[in]     number Graphic.
 * \param[in]     x      Horizontal place on the screen.
 * \param[in]     y      Vertical place on the screen.
 */
static void draw_wheel(u32 *screen, int number, int x, int y)
{
  draw_graphic(screen, number, x, y, WHEEL_BOTTOM - 1 - y);
}

/**
 * Draw the flames of the boost
 *
 * Draws flames from both exhausts while the boost is on. The original changes
 * the flames with every frame.
 *
 * \param[in,out] screen Screen to draw in.
 */
static void draw_flames(scrstate_t *state, u32 *screen)
{
  static const u8 left[] = {0x06, 0x07, 0x31}, right[] = {0x08, 0x09, 0x32};

  if (!state->boost_active_flag)
    return;
  if (++state->flame_animation_frame >= 3)
    state->flame_animation_frame = 0;
  draw_placed(screen, left[state->flame_animation_frame]);
  draw_placed(screen, right[state->flame_animation_frame]);
}

/**
 * updateGameMessageDisplay: Draw a message
 *
 * Draws the current message, if there is one, in the colour that makes it
 * blink. Each group of four bytes in the table has a flag, which starts the
 * second row, then three characters.
 *
 * \param[in,out] screen Screen to draw in.
 */
void draw_message(scrstate_t *state, u32 *screen)
{
  int       timer;  /* countdown of the blinking */
  int       colour; /* colour of the text */
  const u8 *p;      /* next byte of the message */
  int       x;      /* horizontal place of the next character */
  int       y;      /* vertical place of the row */
  int       groups; /* groups left to draw */
  int       i;      /* character in the group */

  timer = state->blink_countdown_timer;
  if (!NEGATIVE(state->game_message_active_flag) ||
      NEGATIVE(state->pause_state))
    return;
  if (((timer > 0 && timer < 3) || NEGATIVE(timer)) &&
      state->game_message_index != MESSAGE_FIRE)
    return;
  colour = state->blink_flag ? 15 : 0;
  p      = game_data + MESSAGES + state->game_message_index;
  x      = 136;
  y      = state->game_message_mode == 2 ? 37 : 32;
  for (groups = state->game_message_mode; groups > 0; groups--)
  {
    if (*p++ == '!')
    { /* the second row */
      x = 136;
      y = 42;
    }
    for (i = 0; i < 3; i++, p++)
    {
      if (*p == '<')
      { /* half a space */
        x += 4;
        continue;
      }
      draw_character(screen, x, y, *p, colour);
      x += 8;
    }
  }
}

/**
 * lbC0569E2: Draw the cockpit
 *
 * Draws everything which is over the view: dust or sparks, the chains, the car
 * and the message. The wheels are sprites in the original, so
 * draw_wheel_sprites() adds the rest of them.
 *
 * \param[in,out] screen Screen to draw in.
 */
void draw_cockpit(scrstate_t *state, u32 *screen)
{
  if (!state->race_start_timer && NEGATIVE(state->off_track_state_flags))
    scrape_ground(state, screen);
  scrape_edge(state, screen);
  draw_chains(state, screen);
  draw_placed(screen, LEFT_TOP);
  draw_placed(screen, RIGHT_TOP);
  update_suspension(state);
  draw_wheel(screen,
             RIGHT_WHEEL + state->wheel_rotation_frame,
             256,
             state->right_wheel_height);
  draw_wheel(screen,
             LEFT_WHEEL + 2 - state->wheel_rotation_frame,
             32,
             state->left_wheel_height);
  draw_placed(screen, ENGINE);
  draw_placed(screen, LEFT_EXHAUST);
  draw_placed(screen, RIGHT_EXHAUST);
  draw_flames(state, screen);
  if (NEGATIVE(state->frame_processing_flag))
    draw_message(state, screen); /* before that, the original's is not seen */
}

/**
 * updateWheelGraphics: Turn the wheels
 *
 * Moves the front wheels on to their next graphic when the speed of the car
 * has added up to enough. This is the part of the original routine which runs
 * at each vertical blank.
 */
void turn_wheels(scrstate_t *state)
{
  state->wheel_animation_accumulator += HIGH(state->wheel_speed);
  if (state->wheel_animation_accumulator < 0x100)
    return;
  state->wheel_animation_accumulator -= 0x100;
  state->wheel_rotation_frame += state->car_local_velocity[Z] < 0 ? 2 : 1;
  if (state->wheel_rotation_frame >= 3)
    state->wheel_rotation_frame -= 3;
}

/**
 * updateWheelGraphics: Draw the sprites of the wheels
 *
 * Draws the lower parts of the wheels, which the Amiga shows as sprites. This
 * is the other part of the original routine.
 *
 * \param[in,out] screen Screen to draw in.
 */
void draw_wheel_sprites(scrstate_t *state, u32 *screen)
{
  int right; /* graphic of the right wheel */
  int left;  /* graphic of the left wheel */

  right = WHEEL_SPRITES + state->wheel_rotation_frame;
  left  = WHEEL_SPRITES + 5 - state->wheel_rotation_frame;
  draw_sprite(screen,
              right + (state->right_wheel_height < HIGH_WHEEL ? 6 : 0),
              state->right_wheel_height);
  draw_sprite(screen,
              left + (state->left_wheel_height < HIGH_WHEEL ? 6 : 0),
              state->left_wheel_height);
}
