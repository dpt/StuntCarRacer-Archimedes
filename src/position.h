#ifndef POSITION_H
#define POSITION_H

#include "state.h"

void calculate_camera_transform(game_state *g);
int  locate_player(game_state *g);
void place_player(game_state *g, int segment);

/* Turn a point in the current segment's track data to the view's direction. */
void transform_segment(game_state *g, int segment);
void centre_transform(game_state *g, int a, int b, int *x, int *y);

#endif
