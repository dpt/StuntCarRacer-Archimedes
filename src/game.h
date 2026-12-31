/*
 * A race from start to finish. A host does this:
 *
 *     prepare_track(g);           for g->currentTrackID
 *     draw_preview(), if wanted
 *     start_race(g);
 *     show g->screen[shown_screen(g)]
 *     do {
 *         call race_tick(g) for each 50th of a second that has passed
 *         put the player's controls in g->inputStateFlags
 *         is_over = race_picture(g, how many 50ths passed);
 *         show g->screen[shown_screen(g)]
 *     } while (!is_over);
 *     wait for the player to press fire
 *     end_race(g);
 */
#ifndef GAME_H
#define GAME_H

#include "state.h"

#define RACE_PALETTE  0x11a84           /* in the game's data */
#define SAMPLE_ENGINE 7                 /* it repeats until the host stops it */

void prepare_track(game_state *g);
void start_race(game_state *g);
int  race_picture(game_state *g, int time);     /* returns 1 at the end */
void end_race(game_state *g);
void race_tick(game_state *g);                  /* but not while the race is paused */
void show_pause(game_state *g);                 /* on the picture that is shown now */
int  shown_screen(game_state *g);

#endif
