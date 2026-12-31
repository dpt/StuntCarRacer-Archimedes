#ifndef OPPONENT_H
#define OPPONENT_H

#include "state.h"

/* One step, after locate_player(); on_map is what that returned. */
void update_opponent(game_state *g, int on_map);

/* Put the opponent's car above the road at its segment and lateral position. */
void place_opponent(game_state *g);

/*
 * Put the edges of the road at a distance along the current segment in points
 * 0 to 3 of g->trackCoordinatesX and Y: left and right, then the next two.
 */
void find_road_edges(game_state *g, int distance);

/*
 * Set a point part of the way from point a to point b, or if beyond, the same
 * way on from point b.
 */
void interpolate_point(game_state *g, int to, int a, int b, int fraction, int beyond);

#endif
