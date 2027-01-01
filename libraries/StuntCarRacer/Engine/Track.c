/**
 * Track.c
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
 * Track data: loading a track and reading its segments.
 *
 * A track is a ring of segments. Each has a shape, which many segments share,
 * and a list of heights for each edge of the road.
 */

#include "StuntCarRacer/Engine/State.h"
#include "StuntCarRacer/Engine/Track.h"

/* ----------------------------------------------------------------------- */

/* Offsets in the game data. */
#define DIFFICULTY       0x1172c /* lbW01172C */
#define TRACK_GEOMETRY   0x10882
#define GEOMETRY_OFFSETS 0x108a2
#define TRACK_OFFSETS    0x109a2
#define SPECIAL_SEGMENTS 0x4cbc4

#define DRAWBRIDGE_TRACK    5
#define DRAWBRIDGE_FIRST    0x33 /* its segments */
#define DRAWBRIDGE_LAST     0x37
#define DRAWBRIDGE_APPROACH 0x30
#define DRAWBRIDGE_PERIOD   0xc0

const u8 *game_data;

/**
 * Find the offset of a list of heights
 *
 * Reads the table of offsets.
 *
 * \param[in] index Index of the list. Bit 7 is ignored.
 *
 * \return          Offset for geometry().
 */
static int geometry_offset(int index)
{
  const u8 *p; /* entry in the table */

  p = game_data + GEOMETRY_OFFSETS + (index & 0x7f) * 2;
  return p[0] << 8 | p[1];
}

/**
 * Find a place in the track data
 *
 * Offsets in the track data are little-endian and relative to $B100.
 *
 * \param[in] offset Offset, as read from the data.
 *
 * \return           Place in the game's data.
 */
const u8 *geometry(int offset)
{
  return game_data + TRACK_GEOMETRY +
         (((LOW(offset) << 8 | offset >> 8) - 0xb100) & 0xffff);
}

/**
 * Find the heights in a segment
 *
 * The heights of the drawbridge change, so each game has its own copy of
 * those.
 *
 * \param[in] offset Offset of the list.
 *
 * \return           First height.
 */
static const u8 *heights(scrstate_t *state, int offset)
{
  const u8 *p;     /* place in the game's data */
  int       place; /* offset from the heights of the drawbridge */

  p     = geometry(offset);
  place = p - (game_data + DRAWBRIDGE_HEIGHTS);
  return (unsigned)place < DRAWBRIDGE_BYTES ? state->drawbridge + place : p;
}

/**
 * loadTrackSegmentConfiguration: Load a segment
 *
 * Sets the variables which describe the segment: its heights, shape,
 * direction, length and steering.
 *
 * \param[in] segment Segment to load.
 */
void load_segment_configuration(scrstate_t *state, int segment)
{
  int       index;      /* index of a list of heights */
  int       properties; /* shape and direction of the segment */
  const u8 *p;          /* entry in the table, then the shape */

  index                          = state->segment_geometry_indices[segment];
  state->geometry_format_flag    = index;
  state->primary_geometry_offset = geometry_offset(index);
  index = state->segment_alternate_geometry_indices[segment];
  state->segment_alternate_flag    = index >> 7 << 1;
  state->alternate_geometry_offset = geometry_offset(index);
  state->segment_bezier_offset1 = state->segment_interpolation_point1[segment];
  state->segment_bezier_offset2 = state->segment_interpolation_point2[segment];

  properties                 = state->track_segment_properties_table[segment];
  state->segment_slope_flags = properties & 0xc0;
  state->reverse_direction_flag    = (properties & 0x10) << 3;
  state->track_geometry_type_index = properties & 0x0f;
  p = game_data + TRACK_GEOMETRY + state->track_geometry_type_index * 2;
  state->geometry_database_offset  = p[0] << 8 | p[1];
  p                                = geometry(state->geometry_database_offset);
  state->segment_steering_flags    = p[1];
  p                               += p[0];
  state->track_segment_limit       = p[0];
  state->track_segment_limit_doubled    = LOW(p[0] << 1);
  state->max_segment_index              = LOW(p[0] - 2);
  state->max_segment_index_doubled      = LOW(state->max_segment_index << 1);
  state->track_mode_parameter           = LOW((p[0] >> 1) - 1);
  state->track_direction_inversion_flag = (p[1] & 1) << 7;
  state->segment_orientation_primary    = p[2];
  state->segment_orientation_alternate  = p[3];
  state->segment_base_steering_offset   = p[6];
}

/**
 * advanceToNextSegment: Move on to the next segment
 *
 * Goes from the last segment to the first.
 */
void advance_segment(scrstate_t *state)
{
  if (++state->current_segment_index >= state->num_track_segments)
    state->current_segment_index = 0;
}

/**
 * retreatToPreviousSegment: Move back to the previous segment
 *
 * Goes from the first segment to the last.
 */
void retreat_segment(scrstate_t *state)
{
  if (--state->current_segment_index < 0)
    state->current_segment_index = state->num_track_segments - 1;
}

/**
 * Find the heights of one edge of the road
 *
 * Saves finding the list again for each point.
 *
 * \param[in] side 0 or 1.
 *
 * \return         First height, for stored_height().
 */
const u8 *edge_heights(scrstate_t *state, int side)
{
  return heights(state,
                 side ? state->alternate_geometry_offset
                      : state->primary_geometry_offset);
}

/**
 * Read a height as it is stored
 *
 * Even points are on one edge of the road and odd points on the other.
 *
 * \param[in] index Point.
 *
 * \return          Height, before the height of the segment is added.
 */
int raw_point(scrstate_t *state, int index)
{
  return stored_height(edge_heights(state, index & 1),
                       NEGATIVE(state->geometry_format_flag),
                       index >> 1);
}

/**
 * Check whether to draw a cross-section far away
 *
 * The track marks some cross-sections to be drawn at any distance.
 *
 * \param[in] number Cross-section in the segment.
 *
 * \return           Non-zero if it is marked.
 */
int segment_point_is_kept(scrstate_t *state, int number)
{
  const u8 *p; /* list of heights */

  p = heights(state, state->primary_geometry_offset);
  return NEGATIVE(
      p[NEGATIVE(state->geometry_format_flag) ? number * 2 : number]);
}

/**
 * getTrackDataPoint: Find the height of a point
 *
 * Adds the height of the segment to the stored height.
 *
 * \param[in] index Point, as for raw_point().
 *
 * \return          Height in the units of the car's position.
 */
int track_point(scrstate_t *state, int index)
{
  return W(raw_point(state, index) + (index & 1
                                          ? state->segment_bezier_offset2
                                          : state->segment_bezier_offset1)) >>
         5;
}

/**
 * Clear a game
 *
 * Sets all of the state to 0, then copies the heights of the drawbridge.
 */
void init_game(scrstate_t *state)
{
  int i; /* byte */

  for (i = 0; i < (int)sizeof(*state); i++)
    ((u8 *)state)[i] = 0;
  for (i = 0; i < (int)sizeof(state->drawbridge); i++)
    state->drawbridge[i] = game_data[DRAWBRIDGE_HEIGHTS + i];
}

/**
 * initializeSegmentFlags: Forget the segments worked out so far
 *
 * Marks all of them as not yet processed.
 */
void clear_segment_flags(scrstate_t *state)
{
  int i; /* entry */

  for (i = 0; i < 32; i++)
  {
    state->track_segment_data[60 + i]     = -0x8000;
    state->segment_processed_flags[i * 2] = 0x80;
  }
}

/* ----------------------------------------------------------------------- */

/**
 * initializeLookupTables: Build the map
 *
 * Finds which segment is on each square of the map. A square without one has
 * $FF.
 */
void build_segment_grid(scrstate_t *state)
{
  int i; /* square, then segment */

  for (i = 0; i < 256; i++)
    state->track_segment_grid[i] = 0xff;
  for (i = 0; i < state->num_track_segments; i++)
    state->track_segment_grid[state->track_segment_coordinates[i]] = i;
}

/**
 * initializeTrackDifficultyParameters: Set the opponent's skill
 *
 * Chooses at random how well the opponent drives on this track, within limits
 * from a table. The super league has its own values.
 */
static void set_difficulty(scrstate_t *state)
{
  int       i; /* count of random numbers */
  const u8 *p; /* limits for the track */

  if (state->additional_player_count && state->current_race_number)
    return;
  for (i = 0; i < 256; i++)
    next_random(&state->random);
  p = game_data + DIFFICULTY + state->current_track_id +
      (state->current_player_context ? 0x20 : 0);
  state->damage_frame_limit =
      state->track_metadata_buffer[state->current_player_context ? 1 : 0];
  state->ai_look_ahead_distance =
      LOW((next_random(&state->random) & p[0]) + p[8]);
  state->ai_cornering_skill =
      LOW((next_random(&state->random) & p[16]) + p[24]);
}

/**
 * Set the opponent's speed limits
 *
 * Finds how fast the opponent may go on each segment. Working backwards, the
 * limit rises by 10 a segment from each bend or obstacle. Bit 7 marks an
 * obstacle and the three segments before it.
 */
static void set_opponent_limits(scrstate_t *state)
{
  int limit;    /* limit that the next segment starts from */
  int marked;   /* segments left to mark */
  int segment;  /* segment */
  int obstacle; /* obstacle on the segment, or -1 */
  int v;        /* limit of this segment */

  limit  = 0x7c;
  marked = 0;
  for (segment = state->num_track_segments - 1; segment >= 0; segment--)
  {
    for (obstacle = state->obstacle_count - 1; obstacle >= 0; obstacle--)
      if (state->obstacle_segment_indices[obstacle] == segment)
        break;
    if (obstacle >= 0)
    {
      v = state->obstacle_types[obstacle];
      if (NEGATIVE(v))
        marked = 3;
      limit = v & 0x7f;
    }
    else
    {
      if (NEGATIVE(game_data[GEOMETRY_TYPES +
                             (state->track_segment_properties_table[segment] &
                              0x0f)]))
      {
        limit = LOW(state->ai_cornering_skill - 10);
        v     = state->ai_cornering_skill;
      }
      else
      {
        if (!NEGATIVE(limit + 10))
          limit = LOW(limit + 10);
        v = limit;
      }
      if (marked)
      {
        marked--;
        v |= 0x80;
      }
    }
    state->segment_visibility_data[segment] = v;
  }
}

/**
 * processTrackDataBuffer: Unpack a track
 *
 * Unpacks the track chosen by current_track_id. Some segments are packed as
 * repeats of the one before, and some have fixed heights.
 */
void load_track(scrstate_t *state)
{
  static const s8 step[4] = {0x10, 1, -0x10, -1}; /* map squares are $zx */
  const u8       *p;         /* next byte of the packed track */
  int             height[2]; /* height reached on each edge */
  int             previous;  /* last shape read */
  int             repeat;    /* repeats left */
  int             square;    /* square of the map, $zx */
  int             segment;   /* segment, then entry in the lists that follow */
  int             packed;    /* shape of the segment */
  int             type;      /* kind of segment */
  const u8       *special;   /* heights for a special segment */
  int             alternate; /* index of the heights of the odd edge */
  int             side;      /* edge of the road */
  int             last;      /* last point on that edge */

  p = game_data + TRACK_OFFSETS + state->current_track_id * 2;
  p = geometry(p[0] << 8 | p[1]);
  state->num_track_segments        = *p++;
  state->player_spawn_segment      = *p++;
  state->lap_approach_segment      = *p++;
  state->finish_line_segment_index = *p++;
  height[0] = height[1]  = W(p[1] << 8 | p[0]);
  p                     += 2;

  state->segment_alternate_flag    = 0;
  state->segment_progress_distance = 0;
  previous = repeat = square = 0;
  for (segment = 0; segment < state->num_track_segments; segment++)
  {
    /* A low nibble of 15 repeats the segment before it. */
    while (!repeat && (*p & 0x0f) == 0x0f)
      repeat = *p++ >> 4;
    if (repeat)
    {
      repeat--;
      packed = previous;
      if (packed & 0x10)
        packed ^= 0xc0;
      square = LOW(square + step[packed >> 6]);
    }
    else
    {
      packed = previous = *p++;
      square            = *p++;
    }
    state->track_segment_coordinates[segment] = square;
    type                                      = packed & 0x0f;
    if (type >= 0x0c)
    {
      special = game_data + SPECIAL_SEGMENTS + type - 0x0c;
      state->track_segment_properties_table[segment] = previous & 0xf0;
      state->segment_geometry_indices[segment]       = special[0];
      alternate                                      = special[2];
    }
    else
    {
      state->track_segment_properties_table[segment] = previous;
      state->segment_geometry_indices[segment] = alternate = *p++;
      if (!(packed & 0x20))
        alternate = *p++;
    }
    state->segment_alternate_geometry_indices[segment] =
        (alternate & 0x7f) | state->segment_alternate_flag << 6;
    state->segment_world_positions[segment] =
        W(state->segment_progress_distance << 5);

    load_segment_configuration(state, segment);
    state->segment_alternate_flag =
        (state->segment_alternate_flag + state->max_segment_index) & 2;
    state->segment_progress_distance =
        (state->segment_progress_distance + state->track_mode_parameter) &
        0xffff;

    /* Each segment starts at the height where the last one ended. */
    for (side = 0; side < 2; side++)
    {
      last         = state->track_mode_parameter * 2 + side;
      height[side] = W(height[side] - raw_point(state, side));
      (side ? state->segment_interpolation_point2
            : state->segment_interpolation_point1)[segment] = height[side];
      height[side] = W(height[side] + raw_point(state, last));
    }
  }
  state->primary_geometry_offset =
      state->alternate_geometry_offset; /* as the original leaves it */

  state->lap_line_segment =
      state->lap_approach_segment + 1 < state->num_track_segments
          ? state->lap_approach_segment + 1
          : 0;
  state->start_world_position = W(state->segment_progress_distance << 5);
  for (segment = 0; segment < 4; segment++)
    state->track_metadata_buffer[segment] = *p++;
  state->obstacle_count      = *p++;
  state->track_feature_count = *p++;
  for (segment = 0; segment < state->obstacle_count; segment++)
  {
    state->obstacle_segment_indices[segment] = *p++;
    state->obstacle_types[segment]           = *p++;
  }
  for (segment = 0; segment < state->track_feature_count; segment++)
    state->track_feature_data[segment] = *p++;
  set_difficulty(state);
  set_opponent_limits(state);
}

/* ----------------------------------------------------------------------- */

/**
 * Check whether a segment is on the drawbridge
 *
 * The drawbridge has five segments.
 *
 * \param[in] segment Segment to check.
 *
 * \return            Non-zero if it is.
 */
static int on_drawbridge(int segment)
{
  return segment >= DRAWBRIDGE_FIRST && segment <= DRAWBRIDGE_LAST;
}

/**
 * Set heights of the far view of the drawbridge
 *
 * The far view has points of its own, which have to follow the drawbridge.
 *
 * \param[in] places Places of four points from the first of the drawbridge.
 * \param[in] height Height to set.
 */
static void set_far_heights(scrstate_t *state, const u8 places[4], int height)
{
  int i; /* point */

  for (i = 0; i < 4; i++)
    state->far_points[state->far_start[DRAWBRIDGE_FIRST] + places[i]] = height;
}

/**
 * animateDrawBridge: Raise and lower the drawbridge
 *
 * Moves it while no car is near. Each half is a straight slope, and the two
 * are mirror images.
 *
 * \return 1 if it moved, or 0.
 */
int animate_drawbridge(scrstate_t *state)
{
  static const u8 near[4] = {3, 6, 38, 41}, middle[4] = {10, 13, 31, 34};
  int             phase; /* place in the cycle, then distance from its middle */
  int             step;  /* rise between two points */
  int             height; /* height of the point */
  u8             *p;      /* heights of the drawbridge */
  int             from;   /* offset of the point */

  if (state->current_track_id != DRAWBRIDGE_TRACK)
    return 0;
  if (on_drawbridge(state->player_segment_index) ||
      on_drawbridge(state->opponent_segment_index) ||
      (state->draw_bridge_active &&
       state->opponent_segment_index >= DRAWBRIDGE_APPROACH &&
       state->opponent_segment_index <= DRAWBRIDGE_LAST))
  {
    state->draw_bridge_active = 0x0c;
    return 0;
  }
  state->draw_bridge_active = 0;
  phase                     = LOW(state->draw_bridge_animation_phase +
                                  state->frames_since_copperlist_update);
  if (phase >= DRAWBRIDGE_PERIOD)
    phase = 0;
  state->draw_bridge_animation_phase  = phase;
  phase                              -= DRAWBRIDGE_PERIOD / 2;
  if (phase < 0)
    phase = ~phase;

  step   = phase * 5 + 0x80;
  height = 0;
  p      = state->drawbridge;
  for (from = 2; from <= 0x20; from += 2)
  {
    if (from != 0x12)
      height += step; /* where two segments meet, both have the point */
    p[from] = p[0x46 - from] = height >> 8 | (from == 0x20 ? 0x80 : 0);
    p[from + 1] = p[0x47 - from] = LOW(height);
  }
  state->segment_progress_distance = height;
  if (state->draw_bridge_update_flag)
  {
    /* The original takes one byte from the wrong place. */
    height = W(((p[0x10] << 8 | p[0x13]) & 0x7fff) +
               state->segment_interpolation_point1[DRAWBRIDGE_FIRST]);
    set_far_heights(state, near, height);
    height = W(((p[0x20] << 8 | p[0x21]) & 0x7fff) +
               state->segment_interpolation_point1[DRAWBRIDGE_FIRST + 1]);
    set_far_heights(state, middle, height);
  }
  state->draw_bridge_update_flag = 0x80;
  return 1;
}
