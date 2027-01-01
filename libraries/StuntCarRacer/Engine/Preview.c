/**
 * Preview.c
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
 * The track preview: the whole of a track, seen from one of four sides.
 */

#include "StuntCarRacer/StuntCarRacer.h"
#include "StuntCarRacer/Engine/Paint.h"
#include "StuntCarRacer/Engine/Picture.h"
#include "StuntCarRacer/Engine/Position.h"
#include "StuntCarRacer/Engine/Scene.h"
#include "StuntCarRacer/Engine/State.h"

/* ----------------------------------------------------------------------- */

#define PREVIEW_IMAGE 0x1d294
#define TRACK_NAMES   0x106aa
#define NAME_LENGTH   15
#define NAME_COLUMNS  0x52b9a /* trackDisplayYOffsets */
#define TEXT          0x55c54 /* leagueTextTable */
#define THE           0x5b
#define INSTRUCTIONS  0x2f
#define TEXT_END      0xff
#define CHARACTER     7

/**
 * Draw some text
 *
 * Draws until the end of the text or the given length.
 *
 * \param[in,out] screen Screen to draw in.
 * \param[in]     x      Horizontal place on the screen.
 * \param[in]     y      Vertical place on the screen.
 * \param[in]     text   Text, which $FF can end.
 * \param[in]     length Most characters to draw.
 * \param[in]     colour Colour, 0 to 15.
 *
 * \return               Horizontal place after the text.
 */
static int draw_text(
    u32 *screen, int x, int y, const u8 *text, int length, int colour)
{
  for (; length > 0 && *text != TEXT_END; length--, x += CHARACTER)
    draw_character(screen, x, y, *text++, colour);
  return x;
}

/**
 * renderTrackPreviewSegment: Draw a square of the map
 *
 * Turns the place to suit the side it is seen from, then draws the track
 * segment there, if there is one.
 *
 * \param[in,out] view Top left of the view in the screen.
 * \param[in]     x    Squares across from the camera.
 * \param[in]     z    Squares away from the camera.
 */
static void draw_square(scrstate_t *state, u32 *view, int x, int z)
{
  int swap;    /* holds x during the exchange */
  int segment; /* track segment in the square */

  if (state->camera_rotation_flags & 0x40)
  {
    swap = x;
    x    = z;
    z    = -swap;
  }
  if (state->camera_rotation_flags & 0x80)
  {
    x = -x;
    z = -z;
  }
  x += state->track_view_offset_x;
  z += state->track_view_offset_y;
  if ((unsigned)x >= 16 || (unsigned)z >= 16)
    return;
  segment = state->track_segment_grid[z << 4 | x];
  if (segment == 0xff)
    return;
  build_preview_segment(state, segment);
  paint_preview_segment(state, view);
}

/**
 * runTrackPreviewScreen: Draw the track preview
 *
 * Draws the background, the name of the track, the instructions and the track.
 * Goes from far to near, and in each row from both ends to the middle, so that
 * near segments cover far ones. Includes renderTrackPreview and
 * renderTrackPreviewGrid.
 *
 * \param[in,out] screen Screen to draw in.
 * \param[in]     side   Side to look from, 0 to 3.
 */
void scr_draw_preview(scrstate_t *state, u32 *screen, int side)
{
  static const u8 camera_x[4] = {4, 0, 4, 8}, camera_z[4] = {0, 4, 8, 4};
  int             x;    /* place of the text, then squares across */
  u32            *view; /* top left of the view */
  int             z;    /* squares away from the camera */

  unpack_image(game_data + PREVIEW_IMAGE, screen);
  x = game_data[NAME_COLUMNS + state->current_track_id] * CHARACTER;
  x = draw_text(screen, x, 172, game_data + TEXT + THE, NAME_LENGTH, 15);
  draw_text(screen,
            x,
            172,
            game_data + TRACK_NAMES + state->current_track_id * 16,
            NAME_LENGTH,
            15);
  draw_text(screen, 3 * CHARACTER, 192, game_data + TEXT + INSTRUCTIONS, 99, 3);

  side                     &= 3;
  state->camera_world[X]    = camera_x[side] << 24;
  state->camera_world[Y]    = 0x03f00000;
  state->camera_world[Z]    = camera_z[side] << 24;
  state->camera_angle[Y]    = W(side << 14);
  state->viewport_center_y  = 0x700;
  calculate_camera_transform(state);

  /* From far to near, and in each row from both ends to the middle. */
  view = screen + VIEW_Y * ROW_WORDS + VIEW_X / 8;
  for (z = 16; z >= 0; z--)
  {
    for (x = 8; x > 0; x--)
      draw_square(state, view, x, z);
    for (x = -8; x <= 0; x++)
      draw_square(state, view, x, z);
  }
}
