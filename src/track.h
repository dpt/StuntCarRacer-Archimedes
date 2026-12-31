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
int  raw_point(int index);
int  segment_point_is_kept(int number);
int  track_point(int index);
void clear_segment_flags(void);
int  animate_drawbridge(void);          /* call once for each picture */

/* The road in the distance, made by build_far_points() in scene.c. */
#define FAR_WORDS 600
extern int16_t  far_points[FAR_WORDS];  /* segmentGeometryData */
extern int      far_start[100];         /* segmentDataPointers, as places in far_points */
extern int      far_end;
extern uint8_t  render_depth[100];      /* segmentRenderDepthTable */

/* The track data at an offset; it is little-endian. */
const uint8_t *geometry(int offset);

static inline int word_at(const uint8_t *p)
{
    return W(p[1] << 8 | p[0]);
}

#endif
