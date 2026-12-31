#ifndef RACE_H
#define RACE_H

#include "state.h"

/* Clear the state for a race; then place the opponent and the player. */
void prepare_race(game_state *g);

/*
 * Call these once for each picture, after the steps of the simulation. The
 * host puts the number of 50ths of a second since the last picture in
 * framesSinceCopperlistUpdate, and counts creakingSoundCooldownTimer down to
 * zero at 50 Hz.
 */
void update_damage(game_state *g);
void update_timers(game_state *g);
int  race_over(game_state *g);          /* the player loses if nobody finished */
int  opponent_leads(game_state *g);
int  car_needs_replacing(game_state *g); /* put it back at lastValidSegmentIndex */

#endif
