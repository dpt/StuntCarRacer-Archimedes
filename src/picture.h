/*
 * Pictures of 320 x 200 pixels, the graphics cut from them and text.
 *
 * A row has ROW_WORDS words of eight 4-bit pixels, the leftmost lowest.
 */
#ifndef PICTURE_H
#define PICTURE_H

#include <stdint.h>

#define ROW_WORDS      40
#define PICTURE_HEIGHT 200

/* The part of a race's screen that changes with each frame: the view... */
#define VIEW_X 32
#define VIEW_Y 16
/* ...and, below its ends, two pieces as wide as a wheel. */
#define WHEEL_WIDTH  32
#define WHEEL_BOTTOM 160

/* Offset of the race's background, which also has graphics in it. */
#define BACKGROUND_IMAGE 0x11aa4

void unpack_image(const uint8_t *data, uint32_t *picture);

/* Cut the graphics out of the game's data. Call this once, before the rest. */
void load_graphics(void);

int graphic_rows(int number);

/* Draw the top rows of a graphic, but only in the parts of the screen above. */
void draw_graphic(uint32_t *screen, int number, int x, int y, int rows);

/* The same at its own place. */
void draw_placed(uint32_t *screen, int number);

/* All of a graphic at a place anywhere on the screen; x is a multiple of 8. */
void draw_fixed(uint32_t *screen, int number, int x, int y);

void draw_background(uint32_t *screen);

void fill_box(uint32_t *screen, int x, int y, int width, int height, int colour);

/* The Amiga's sprite for a wheel, in the nearest colours. */
void draw_sprite(uint32_t *screen, int number, int y);

/* Leaves what is behind the character. */
void draw_character(uint32_t *screen, int x, int y, int c, int colour);

#endif
