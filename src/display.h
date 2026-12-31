/*
 * What the simulation asks of the display; panel.c does it. The crack
 * and the holes in the damage bar are both seen and used: a crack crosses a
 * hole at once, so the simulation has to know what the bar looks like.
 *
 * Positions are pixels in the original's 320 x 200 screen.
 */
#ifndef DISPLAY_H
#define DISPLAY_H

#include "state.h"

/* Graphics that show who won the last lap and who leads. */
#define ICON_LEADER_PLAYER   0x0f
#define ICON_LEADER_OPPONENT 0x10
#define ICON_LAP_PLAYER      0x11
#define ICON_LAP_OPPONENT    0x12

int  damage_bar_solid(game_state *g, int x, int y); /* the pixel is not colour 0 */
void draw_crack(game_state *g, int x, int y, int colour);  /* black at y and y - 1, colour at y - 2 */
void draw_hole(game_state *g, int position, int is_new);
void draw_lap_time(game_state *g, int slot, int row, int hundredths);
void draw_lap_number(game_state *g, int lap);
void draw_icon(game_state *g, int icon);
void draw_fuel(game_state *g);

#endif
