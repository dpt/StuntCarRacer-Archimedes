/*
 * Drawing the view from the car: horizon, mountains, road and opponent.
 */
#ifndef PAINT_H
#define PAINT_H

#include <stdint.h>

void paint_scene(uint32_t *view);       /* after build_scene(); view is its top left, in a picture */

#endif
