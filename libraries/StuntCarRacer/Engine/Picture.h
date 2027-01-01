/**
 * Picture.h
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
 * Pictures of 320 x 200 pixels, the graphics cut from them and text. A row
 * has ROW_WORDS words of eight 4-bit pixels, the leftmost lowest.
 */

#ifndef STUNTCARRACER_PICTURE_H
#define STUNTCARRACER_PICTURE_H

#include "C99/Types.h"

#include "StuntCarRacer/StuntCarRacer.h"

/* ----------------------------------------------------------------------- */

#define ROW_WORDS      SCR_ROW_WORDS
#define PICTURE_HEIGHT SCR_HEIGHT

/* The part of a race's screen that changes with each frame: the view... */
#define VIEW_X 32
#define VIEW_Y 16
/* ...and, below its ends, two pieces as wide as a wheel. */
#define WHEEL_WIDTH  32
#define WHEEL_BOTTOM 160

/* Offset of the race's background, which also has graphics in it. */
#define BACKGROUND_IMAGE 0x11aa4

/* First of the graphics that are hardware sprites on the Amiga. */
#define WHEEL_SPRITES 0x25

#define CHARACTER_WIDTH 7
#define TEXT_END        0xff

/* ----------------------------------------------------------------------- */

/**
 * Unpack a picture.
 *
 * \param[in] data     Packed picture.
 * \param[out] picture Picture.
 */
void unpack_image(const u8 *data, u32 *picture);

/**
 * Draw part of an image that is not packed.
 *
 * \param[in,out] screen Picture.
 * \param[in] x          X of the left, a multiple of 8.
 * \param[in] y          Y of the top.
 * \param[in] data       First word of the part in the image.
 * \param[in] groups     Width in groups of 16 pixels.
 * \param[in] rows       Height.
 */
void draw_image(
    u32 *screen, int x, int y, const u8 *data, int groups, int rows);

/**
 * Colour what is round a shape.
 *
 * \param[in,out] screen Picture.
 * \param[in] x          X of the left, a multiple of 8.
 * \param[in] y          Y of the top.
 * \param[in] shape      Bits, which are 1 inside the shape.
 * \param[in] bytes      Width in groups of 8 pixels.
 * \param[in] rows       Height.
 * \param[in] colour     Colour.
 */
void colour_round(u32      *screen,
                  int       x,
                  int       y,
                  const u8 *shape,
                  int       bytes,
                  int       rows,
                  int       colour);

/**
 * Cut the graphics out of the game's data.
 *
 * Call it once, before the other routines here.
 */
void load_graphics(void);

/**
 * Find the height of a graphic.
 *
 * \param[in] number Graphic.
 *
 * \return Number of rows.
 */
int graphic_rows(int number);

/**
 * Draw the top rows of a graphic.
 *
 * Draws only in the parts of the screen that change with each frame.
 *
 * \param[in,out] screen Picture.
 * \param[in] number     Graphic.
 * \param[in] x          X of the left.
 * \param[in] y          Y of the top.
 * \param[in] rows       Number of rows.
 */
void draw_graphic(u32 *screen, int number, int x, int y, int rows);

/**
 * Draw a graphic at its own place.
 *
 * Draws only in the parts of the screen that change with each frame.
 *
 * \param[in,out] screen Picture.
 * \param[in] number     Graphic.
 */
void draw_placed(u32 *screen, int number);

/**
 * Draw all of a graphic.
 *
 * Draws anywhere on the screen.
 *
 * \param[in,out] screen Picture.
 * \param[in] number     Graphic.
 * \param[in] x          X of the left, a multiple of 8.
 * \param[in] y          Y of the top.
 */
void draw_fixed(u32 *screen, int number, int x, int y);

/**
 * Draw the race's background.
 *
 * \param[out] screen Picture.
 */
void draw_background(u32 *screen);

/**
 * Fill a box.
 *
 * \param[in,out] screen Picture.
 * \param[in] x          X of the left.
 * \param[in] y          Y of the top.
 * \param[in] width      Width.
 * \param[in] height     Height.
 * \param[in] colour     Colour.
 */
void fill_box(u32 *screen, int x, int y, int width, int height, int colour);

/**
 * Draw the Amiga's sprite for a wheel.
 *
 * Uses the nearest colours.
 *
 * \param[in,out] screen Picture.
 * \param[in] number     Sprite.
 * \param[in] y          Y of the top.
 */
void draw_sprite(u32 *screen, int number, int y);

/**
 * Draw a character.
 *
 * Leaves what is behind it.
 *
 * \param[in,out] screen Picture.
 * \param[in] x          X of the left.
 * \param[in] y          Y of the top.
 * \param[in] c          Character.
 * \param[in] colour     Colour.
 */
void draw_character(u32 *screen, int x, int y, int c, int colour);

/**
 * Draw a small character.
 *
 * \param[in,out] screen Picture.
 * \param[in] x          X of the left.
 * \param[in] y          Y of the top.
 * \param[in] c          Character.
 * \param[in] colour     Colour.
 */
void draw_small_character(u32 *screen, int x, int y, int c, int colour);

/**
 * Draw some text.
 *
 * \param[in,out] screen Picture.
 * \param[in] x          X of the left.
 * \param[in] y          Y of the top.
 * \param[in] text       Text, which $FF can end.
 * \param[in] length     Most characters to draw.
 * \param[in] colour     Colour.
 *
 * \return X after the text.
 */
int draw_text(
    u32 *screen, int x, int y, const u8 *text, int length, int colour);

#endif /* STUNTCARRACER_PICTURE_H */
