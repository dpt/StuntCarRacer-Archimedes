/*
 * The screen that shows a whole track before a race.
 */
#ifndef PREVIEW_H
#define PREVIEW_H

#include <stdint.h>
#include "state.h"

#define PREVIEW_PALETTE 0x1d274         /* in the game's data */

/*
 * Draw all of it, seen from one of four sides, after prepare_track(). Race
 * set-up clears what this changes.
 */
void draw_preview(game_state *g, uint32_t *screen, int side);

#endif
