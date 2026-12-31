/*
 * Drawing the view from the car: horizon, mountains, road and opponent.
 */
#ifndef PAINT_H
#define PAINT_H

#include <stdint.h>
#include "state.h"

void paint_scene(game_state *g, uint32_t *view); /* after build_scene(); view is its top left, in a picture */
void paint_preview_segment(game_state *g, uint32_t *view); /* after build_preview_segment() */

#endif
