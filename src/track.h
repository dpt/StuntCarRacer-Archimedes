#ifndef TRACK_H
#define TRACK_H

#include <stdint.h>
#include "state.h"

#define GEOMETRY_TYPES 0x109c2          /* bit 7: the car cannot start here */

void init_game(game_state *g);          /* call this before any other routine */
void load_track(game_state *g);
void build_segment_grid(game_state *g);
void load_segment_configuration(game_state *g, int segment);
void advance_segment(game_state *g);
void retreat_segment(game_state *g);
int  raw_point(game_state *g, int index);
int  segment_point_is_kept(game_state *g, int number);
int  track_point(game_state *g, int index);
void clear_segment_flags(game_state *g);
int  animate_drawbridge(game_state *g); /* call once for each picture */

/* The track data at an offset; it is little-endian. */
const uint8_t *geometry(int offset);

static inline int word_at(const uint8_t *p)
{
    return W(p[1] << 8 | p[0]);
}

#endif
