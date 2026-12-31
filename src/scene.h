/*
 * The road as seen from the car: the points of its cross-sections, then the
 * lines between them, clipped to the view and listed from near to far.
 */
#ifndef SCENE_H
#define SCENE_H

#include <stdint.h>
#include "state.h"

#define VIEW_WIDTH  256
#define VIEW_HEIGHT 128

/*
 * A line is a flag byte and, in the low bits, its place in line_buffer. There
 * it has the lower and upper y, the x at each of these, then the x on each row
 * from the bottom up, and LINE_END.
 */
#define NO_LINE       0x80000000u
#define LINE_AT(g, line) ((g)->line_buffer + ((line) & 0xffff))
#define LINE_OUTSIDE  0x80              /* with an outcode */
#define LINE_SWAPPED  0x40              /* its first end is the upper one */
#define LINE_END      (-0x8000)

void     build_far_points(game_state *g); /* once for each track */
void     build_scene(game_state *g);
void     build_preview_segment(game_state *g, int segment);
void     build_opponent(game_state *g); /* sets opponent_lines */
void     roll_point(game_state *g, int point);
uint32_t draw_line(game_state *g, int from, int to, int whole_height);

#endif
