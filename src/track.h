#ifndef TRACK_H
#define TRACK_H

#include <stdint.h>
#include "state.h"

#define GEOMETRY_TYPES 0x109c2          /* bit 7: the car cannot start here */

void load_track(void);
void build_segment_grid(void);
void load_segment_configuration(int segment);
void advance_segment(void);
void retreat_segment(void);
int  track_point(int index);

/* The track data at an offset; it is little-endian. */
const uint8_t *geometry(int offset);

static inline int word_at(const uint8_t *p)
{
    return W(p[1] << 8 | p[0]);
}

#endif
