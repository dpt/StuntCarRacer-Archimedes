/*
 * Drawing the view from the car: horizon, mountains, road and opponent.
 */
#ifndef PAINT_H
#define PAINT_H

#include <stdint.h>

/* A picture has 320 pixels to a row, eight to a word, the leftmost lowest. */
#define ROW_WORDS 40

void paint_scene(uint32_t *view);       /* after build_scene(); view is its top left */

#endif
