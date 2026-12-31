#ifndef RACE_H
#define RACE_H

/* Clear the state for a race; then place the opponent and the player. */
void prepare_race(void);

/*
 * Call these once for each picture, after the steps of the simulation. The
 * host puts the number of 50ths of a second since the last picture in
 * framesSinceCopperlistUpdate, and counts creakingSoundCooldownTimer down to
 * zero at 50 Hz.
 */
void update_damage(void);
void update_timers(void);
int  race_over(void);           /* the player loses if nobody finished */
int  car_needs_replacing(void); /* put it back at lastValidSegmentIndex */

#endif
