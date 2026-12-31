#ifndef PHYSICS_H
#define PHYSICS_H

/* Steps per original step; the original ran at about 8 steps a second. */
#define FRAMERATE_MULTIPLIER 6
#define TIMESTEP_FACTOR      (0xee / FRAMERATE_MULTIPLIER)

void update_game_physics(void);

#endif
