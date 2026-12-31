/*
 * The road as seen from the car: the points of its cross-sections, then the
 * lines between them, clipped to the view and listed from near to far.
 */
#ifndef SCENE_H
#define SCENE_H

#include <stdint.h>

#define VIEW_WIDTH  256
#define VIEW_HEIGHT 128

/*
 * A line is a flag byte and, in the low bits, its place in line_buffer. There
 * it has the lower and upper y, the x at each of these, then the x on each row
 * from the bottom up, and LINE_END.
 */
#define NO_LINE       0x80000000u
#define LINE_AT(line) (line_buffer + ((line) & 0xffff))
#define LINE_OUTSIDE  0x80              /* with an outcode */
#define LINE_SWAPPED  0x40              /* its first end is the upper one */
#define LINE_END      (-0x8000)

/* No new lines once the buffer holds this many words, as in the original. */
#define LINE_WORDS 5000

enum { LEFT, RIGHT, LEFT_GROUND, RIGHT_GROUND, LEFT_POST, RIGHT_POST, CROSS, LINES };

/* The road from one cross-section to the next; the posts and CROSS are at its far end. */
typedef struct {
    uint32_t line[LINES];
    uint8_t  segment, colour, flags, steering;
} road_section;

#define MAX_SECTIONS 52                 /* renderCommandQueue */
#define LAST_SECTION 47                 /* stop adding here */

extern road_section sections[MAX_SECTIONS];
extern int          section_count;      /* renderCommandQueueOffset / 32 */
extern int          far_section;        /* farSegmentQueueOffset / 32 */
extern int          opponent_section;   /* opponentSegmentQueueOffset / 32, or -1 */
extern int16_t      line_buffer[];
extern int          line_end;

#define OPPONENT_LINES 36
extern uint32_t     opponent_lines[OPPONENT_LINES];

void     build_far_points(void);        /* once for each track */
void     build_scene(void);
void     build_opponent(void);          /* sets opponent_lines */
void     roll_point(int point);
uint32_t draw_line(int from, int to, int whole_height);

#endif
