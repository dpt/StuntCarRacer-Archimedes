#ifndef PHYSICS_H
#define PHYSICS_H

#include "state.h"

/* Steps per original step; the original ran at about 8 steps a second. */
#define FRAMERATE_MULTIPLIER 6
#define TIMESTEP_FACTOR      (0xee / FRAMERATE_MULTIPLIER)

/* The part of a rate that one step takes. */
static inline int per_step(int v)
{
    return v * TIMESTEP_FACTOR >> 8;
}

void update_game_physics(game_state *g);
void calculate_matrices(game_state *g);

/*
 * The height of the road, times 256, between points on its left and right edges,
 * then the next left and right. g->lateralTrackPosition and the low byte of
 * g->forwardPositionIntermediate are the fractions across and along.
 */
int surface_height(game_state *g, const int *point);

#endif
