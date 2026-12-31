/*
 * The parts of a race's screen that stay from one picture to the next: the
 * background, the damage bar and the instruments. All are drawn in both of
 * g->screen. The rest of what is drawn here is declared in display.h.
 */
#ifndef PANEL_H
#define PANEL_H

#include "state.h"

void draw_panel(game_state *g);         /* all of it, after prepare_race() */
void draw_speed(game_state *g);         /* these once for each picture */
void draw_distance(game_state *g);

#endif
