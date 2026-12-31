/*
 * Fills the shapes between the lines that scene.c made. Comments give the
 * original names. Rows are filled from the bottom of a shape to its top.
 */
#include "maths.h"
#include "paint.h"
#include "picture.h"
#include "scene.h"
#include "state.h"

#define OUTCODES 0x0f000000u

#define SKY    7
#define GROUND 13
#define BLACK  0
#define SIDE   15

/* ---- Rows ---- */

static void set_colour(game_state *g, int colour)
{
    g->paint.colour = colour * 0x11111111u;
}

/* Fill from left up to, but not including, right. */
static void span(game_state *g, uint32_t *row, int left, int right)
{
    uint32_t *p, *end;
    uint32_t  first, last, colour;

    colour = g->paint.colour;
    p = row + (left >> 3);
    end = row + (right >> 3);
    first = ~0u << (left & 7) * 4;
    last = (1u << (right & 7) * 4) - 1;
    if (p == end) {
        *p ^= (*p ^ colour) & first & last;
        return;
    }
    *p ^= (*p ^ colour) & first;
    while (++p < end) *p = colour;
    if (last) *p ^= (*p ^ colour) & last;
}

static void fill_rows(game_state *g, int from, int to)
{
    for (; from < to; from++) span(g, g->paint.view + from * ROW_WORDS, 0, VIEW_WIDTH);
}

/* ---- Shapes with three or four sides ---- */

/*
 * scanlinePolygonFill: fill between two lines that start on the same row.
 * When one ends, the next on its side takes over, while any are spare.
 */
static void fill_between(game_state *g, const int16_t *left, const int16_t *next_left,
                         const int16_t *next_right, const int16_t *right, int spare)
{
    uint32_t *row;
    int       y, x1, x2;

    y = *left;
    if (*right != y || y <= 0) return;
    left += 4;
    right += 4;
    row = g->paint.view + (y - 1) * ROW_WORDS;
    for (; y > 0; y--, row -= ROW_WORDS) {
        while ((x1 = *left++) < 0) {
            if (--spare < 0) return;
            left = next_left;
            next_left = next_right;
            if (*left != y) return;
            left += 4;
        }
        while ((x2 = *right++) < 0) {
            if (--spare < 0) return;
            right = next_right;
            next_right = next_left;
            if (*right != y) return;
            right += 4;
        }
        if (x2 > x1) span(g, row, x1, x2);
        else if (x2 < x1 && g->paint.is_car) return;
    }
}

/* sortTriangleVertices */
static void fill_triangle(game_state *g, const int16_t *a, const int16_t *b, const int16_t *c)
{
    if (*a == *c) fill_between(g, a, b, b, c, 1);
    else if (*a == *b) fill_between(g, b, c, c, a, 1);
    else fill_between(g, c, a, a, b, 1);
}

/* renderQuadrilateral: find the two sides that start at the bottom. */
static void fill_quad(game_state *g, const int16_t *a, const int16_t *b, const int16_t *c, const int16_t *d)
{
    if (*a == *d ? *c == *b && *a < *c : *c == *b) fill_between(g, c, d, a, b, 2);
    else if (*a > *d) fill_between(g, b, c, d, a, 2);
    else if (*a < *d) fill_between(g, d, a, b, c, 2);
    else fill_between(g, a, b, c, d, 2);
}

/* Fill a quadrilateral unless a side is missing or it is all outside. */
static void quad(game_state *g, uint32_t a, uint32_t b, uint32_t c, uint32_t d, int colour)
{
    if (a == NO_LINE || b == NO_LINE || c == NO_LINE || d == NO_LINE) return;
    if (a & b & c & d & OUTCODES) return;
    set_colour(g, colour);
    fill_quad(g, LINE_AT(g, a), LINE_AT(g, b), LINE_AT(g, c), LINE_AT(g, d));
}

/* ---- Shapes with any number of sides ---- */

/*
 * The sides form a ring. It begins at RING_BASE; further sides are added at
 * both ends, so that ring_start is before RING_BASE and ring_end after it.
 */
#define RING_BASE 64

/* The first part of initializeEdgeSortBuffers: go once round the ring. */
static void find_bottoms(game_state *g, int first_flag)
{
    const int16_t *line;
    int            i, next, low, high, rising, turned;

    g->paint.bottom_count = 0;
    rising = !(first_flag & LINE_SWAPPED);
    line = LINE_AT(g, g->paint.ring[RING_BASE]);
    next = RING_BASE + 1;
    do {
        low = line[0];
        high = line[1];
        if (next == g->paint.ring_end) next = g->paint.ring_start;
        i = next++;
        line = LINE_AT(g, g->paint.ring[i]);
        if (line[0] == line[1]) {
            turned = i == RING_BASE && first_flag & LINE_SWAPPED && rising;
        } else if (line[0] == high) {
            turned = rising;
        } else if (line[1] == low) {
            rising = 1;
            turned = 0;
        } else {
            turned = 1;
        }
        if (!turned) continue;
        rising = !rising;
        if (rising) continue;
        g->paint.bottoms[g->paint.bottom_count].y = line[0];
        g->paint.bottoms[g->paint.bottom_count].left = i;
        g->paint.bottoms[g->paint.bottom_count++].right = (i == g->paint.ring_start ? g->paint.ring_end : i) - 1;
    } while (i != RING_BASE);
}

/* Is a side one of those from left round to right? */
static int is_between(int side, int left, int right)
{
    if (left > right) return side > left || side <= right;
    return side >= left && side <= right;
}

/*
 * findActiveEdgesForScanline: take the lowest unused bottom between two sides,
 * which is where the shape divides in two. Its y is negative if there is none.
 */
static bottom next_bottom(game_state *g, int left, int right)
{
    static const bottom none = { -1, 0, 0 };
    bottom              result;
    int                 i, found;

    found = -1;
    for (i = g->paint.bottom_count - 1; i >= 0; i--) {
        if (g->paint.bottoms[i].y < 0 || (found >= 0 && g->paint.bottoms[found].y >= g->paint.bottoms[i].y)) continue;
        if (is_between(g->paint.bottoms[i].right, left, right)) found = i;
    }
    if (found < 0) return none;
    result = g->paint.bottoms[found];
    g->paint.bottoms[found].y = -1;
    return result;
}

/* The rest of initializeEdgeSortBuffers. */
static void fill_ring(game_state *g, int first_flag)
{
    const int16_t *left_x, *right_x;
    uint32_t      *row;
    bottom         now, split;
    int            y, x1, x2, depth;

    find_bottoms(g, first_flag);
    now = next_bottom(g, g->paint.ring_start, g->paint.ring_end - 1);
    if (now.y < 0) return;
    left_x = LINE_AT(g, g->paint.ring[now.left]);
    right_x = LINE_AT(g, g->paint.ring[now.right]);
    y = *left_x;
    if (*right_x != y || y < 1 || y > VIEW_HEIGHT) return;
    left_x += 4;
    right_x += 4;
    split = next_bottom(g, now.left, now.right);
    depth = 0;
    for (;;) {
        while (y == split.y) {          /* go on with the left part; the right one waits */
            g->paint.waiting[depth].y = y;
            g->paint.waiting[depth].left = split.left;
            g->paint.waiting[depth].right = now.right;
            g->paint.waiting[depth++].right_x = right_x;
            now.right = split.right;
            right_x = LINE_AT(g, g->paint.ring[now.right]) + 4;
            split = next_bottom(g, now.left, now.right);
        }
        row = g->paint.view + (y - 1) * ROW_WORDS;
        for (; y > 0 && y != split.y; y--, row -= ROW_WORDS) {
            while ((x1 = *left_x++) < 0) {
                if (++now.left == g->paint.ring_end) now.left = g->paint.ring_start;
                if (now.left == now.right) goto part_done;
                left_x = LINE_AT(g, g->paint.ring[now.left]);
                if (*left_x != y) return;
                left_x += 4;
            }
            while ((x2 = *right_x++) < 0) {
                if (now.right == g->paint.ring_start) now.right = g->paint.ring_end;
                if (--now.right == now.left) goto part_done;
                right_x = LINE_AT(g, g->paint.ring[now.right]);
                if (*right_x != y) return;
                right_x += 4;
            }
            if (x2 > x1) span(g, row, x1, x2);
        }
        if (y > 0) continue;
part_done:
        if (--depth < 0) return;
        y = g->paint.waiting[depth].y;
        now.left = g->paint.waiting[depth].left;
        now.right = g->paint.waiting[depth].right;
        right_x = g->paint.waiting[depth].right_x;
        left_x = LINE_AT(g, g->paint.ring[now.left]) + 4;
        split = next_bottom(g, now.left, now.right);
    }
}

/* ---- Closing a shape that goes out of the view ---- */

/* calculateEdgeIntersection: how far round the edge of the view a point is. */
static int around(int x, int y)
{
    if (y == 0) return x;
    if (x == VIEW_WIDTH) return 0x100 + y;
    if (y == VIEW_HEIGHT) return 0x280 - x;
    return 0x300 - y;
}

/* clipLineAndMakeEdge: add a side along the left or right of the view. */
static int add_side(game_state *g, int x, int from, int to, int at_start)
{
    int16_t *p;
    int      n;

    if (g->line_end > LINE_WORDS || (unsigned) from > VIEW_HEIGHT || (unsigned) to > VIEW_HEIGHT) return 0;
    if (at_start) g->paint.ring[--g->paint.ring_start] = g->line_end;
    else g->paint.ring[g->paint.ring_end++] = g->line_end;
    p = g->line_buffer + g->line_end;
    n = from - to;
    *p++ = n < 0 ? to : from;
    *p++ = n < 0 ? from : to;
    *p++ = x;
    *p++ = x;
    for (n = absolute(n); n > 0; n--) *p++ = x;
    *p++ = LINE_END;
    g->line_end = p - g->line_buffer;
    return 1;
}

/* From the first point follow the edge of the view, clockwise, to the second. */
static int follow_edge(game_state *g, int x1, int y1, int x2, int y2, int at_start)
{
    int turn, place;

    turn = 0;
    place = x1;                         /* savedXCoordinate */
    if (x1 != VIEW_WIDTH) {
        if (x1 == 0) goto left_side;
        if (y1 == VIEW_HEIGHT) goto bottom_side;
        if (y1 == 0) goto top_side;
        return 0;
    }
    for (; turn < 3; turn++) {
        if (x2 == VIEW_WIDTH && y1 <= y2) return add_side(g, VIEW_WIDTH, y1, y2, at_start);
        if (!add_side(g, VIEW_WIDTH, y1, VIEW_HEIGHT, at_start)) return 0;
        y1 = VIEW_HEIGHT;
bottom_side:
        if (y2 == VIEW_HEIGHT && place >= x2) return 1;
        place = 0;
left_side:
        if (x2 == 0 && y1 >= y2) return add_side(g, 0, y1, y2, at_start);
        if (!add_side(g, 0, y1, 0, at_start)) return 0;
        y1 = 0;
top_side:
        if (y2 == 0 && place <= x2) return 1;
        place = VIEW_WIDTH;
    }
    return 0;
}

enum { SURFACE, LEFT_SIDE, RIGHT_SIDE };        /* renderingFlag */

/*
 * checkEdgeClippingRequired: join the ends of the ring. The shorter way round
 * is right, except from some places beside the road.
 */
static int close_ring(game_state *g, int x1, int y1, int x2, int y2, int kind)
{
    int distance, swap, side;

    distance = around(x2, y2) - around(x1, y1);
    swap = distance < 0 ? distance > -0x180 : distance >= 0x180;
    if (swap && kind == SURFACE) {
        swap = g->offRoadSideFlags != 0;
    } else if (swap) {
        distance = absolute(g->offsetFromRoadCenter);
        side = kind == LEFT_SIDE ? 2 : 0x80;
        if (g->offRoadSideFlags == side && distance >= 0xc5 && distance < 0x240) {
            if (kind == LEFT_SIDE) swap = (y2 != 0 && (x2 != 0 || y2 >= 0x40)) || y1 <= y2;
            else swap = (y1 != 0 && (x1 != VIEW_WIDTH || y1 >= 0x40)) || y2 <= y1;
        }
    }
    return swap ? follow_edge(g, x2, y2, x1, y1, 1) : follow_edge(g, x1, y1, x2, y2, 0);
}

/* ---- The road ---- */

static int side_colour(game_state *g, int s)
{
    return g->paint.is_plain ? g->paint.trim : g->sections[s].segment & 1 ? g->paint.side : SIDE;
}

/* extractVertexCoordinates: the end of a line, or its start if it was swapped. */
static int end_x(game_state *g, uint32_t line, int flag) { return LINE_AT(g, line)[flag & LINE_SWAPPED ? 2 : 3]; }
static int end_y(game_state *g, uint32_t line, int flag) { return LINE_AT(g, line)[flag & LINE_SWAPPED ? 0 : 1]; }

/*
 * Fill the part of the road, or of one of its sides, between the sections
 * from start to current. Lines called ahead go forwards round the ring from
 * the one across the road at start, and lines called back go backwards.
 */
static void fill_road(game_state *g, int start, int across, int ahead, int back, int kind)
{
    uint32_t line, common;
    int      s, first_flag, ahead_flag, back_flag;

    s = start;
    line = common = g->sections[s].line[across];
    first_flag = back_flag = line >> 24;
    ahead_flag = first_flag ^ LINE_SWAPPED;
    g->paint.ring_start = RING_BASE;
    g->paint.ring_end = RING_BASE + 1;
    g->paint.ring[RING_BASE] = line;
    while (s != 1) {
        common &= line = g->sections[s].line[ahead];
        if (line != NO_LINE) {
            common &= g->sections[s].line[back];
            if (g->sections[s].line[back] == NO_LINE) line = NO_LINE;
        }
        if (line == NO_LINE) {
            if (s == g->paint.section) return;
            break;
        }
        ahead_flag = line >> 24;
        g->paint.ring[g->paint.ring_end++] = line;
        line = g->sections[s].line[back];
        back_flag = line >> 24;
        g->paint.ring[--g->paint.ring_start] = line;
        if (--s == g->paint.current) break;
    }
    if (s != 1 || (s == g->paint.current && start != 1)) {
        common &= line = g->sections[s].line[across];
        if (line == NO_LINE) return;
        g->paint.ring[g->paint.ring_end++] = line;
    } else {                            /* the nearest: close it at the edge of the view */
        common &= line = g->sections[1].line[ahead];
        if (line != NO_LINE) {
            ahead_flag = line >> 24;
            g->paint.ring[g->paint.ring_end++] = line;
        }
        line = g->paint.ring[g->paint.ring_end - 1];
        common &= g->sections[1].line[back];
        if (g->sections[1].line[back] != NO_LINE) {
            back_flag = g->sections[1].line[back] >> 24;
            g->paint.ring[--g->paint.ring_start] = g->sections[1].line[back];
        }
        if (!close_ring(g, end_x(g, line, ahead_flag), end_y(g, line, ahead_flag),
                        end_x(g, g->paint.ring[g->paint.ring_start], back_flag),
                        end_y(g, g->paint.ring[g->paint.ring_start], back_flag), kind)) return;
    }
    if (!(common & OUTCODES)) fill_ring(g, first_flag);
}

#define NO_MORE -2

/* Where a line ends on the next row. After those in the list comes its end. */
static int next_x(const int16_t **p, int last, int *is_last)
{
    int x;

    x = *(*p)++;
    if (x < 0) {
        if (*is_last) return NO_MORE;
        *is_last = 1;
        (*p)--;
        x = last;
    }
    return x ? x : -1;                  /* so that a line to the left edge goes on */
}

/* rasterizeVerticalEdge: draw a line one pixel wide. */
static void draw_edge(game_state *g, uint32_t line, int colour)
{
    const int16_t *p;
    uint32_t      *row;
    int            x, y, next, last, limit, step, is_last;

    if (line == NO_LINE) return;
    p = LINE_AT(g, line);
    if (p[1] >= VIEW_HEIGHT) return;
    y = p[0] - 1;
    x = p[2];
    last = p[3];
    step = x < last ? 1 : -1;
    p += 4;
    if (x == 0 || x == VIEW_WIDTH) {    /* leave out rows along the edge of the view */
        limit = x;
        if (x) x--;
        for (; *p == limit; p++) y--;
        if (*p < 0 && last == limit) return;
    }
    if (y < 0 || y >= VIEW_HEIGHT) return;
    set_colour(g, colour);
    row = g->paint.view + y * ROW_WORDS;
    is_last = 0;
    next = next_x(&p, last, &is_last);
    for (;;) {
        row[x >> 3] ^= (row[x >> 3] ^ g->paint.colour) & 15u << (x & 7) * 4;
        if (x == next) {                /* the last pixel of this row */
            next = next_x(&p, last, &is_last);
            if (next == NO_MORE || --y < 0) return;
            row -= ROW_WORDS;
            if (x == next) continue;
        }
        x += step;
        if (x < 0 || x >= VIEW_WIDTH) return;
    }
}

/* renderTrackSurface */
static void surface(game_state *g)
{
    g->paint.barrier = g->paint.section;
    if (g->sections[g->paint.section].line[CROSS] == NO_LINE) return;
    set_colour(g, g->sections[g->paint.section].flags & 0x20 ? 0 : g->sections[g->paint.section].segment & 1 ? 2 : 1);
    fill_road(g, g->paint.section, CROSS, RIGHT, LEFT, SURFACE);
    if (g->sections[g->paint.section].flags & 1) draw_edge(g, g->sections[g->paint.section].line[CROSS], SIDE);
}

/* renderLeftBarrier and renderRightBarrier, then their Edges */
static void side(game_state *g, int kind)
{
    int s, post;

    post = kind == LEFT_SIDE ? RIGHT_POST : LEFT_POST;
    g->paint.barrier = g->paint.section;
    for (s = g->paint.section; g->sections[s].line[post] == NO_LINE && s > g->paint.current; ) s--;
    if (s > g->paint.current) {
        g->paint.barrier = s;
        set_colour(g, side_colour(g, s));
        if (kind == LEFT_SIDE) fill_road(g, s, post, RIGHT_GROUND, RIGHT, kind);
        else fill_road(g, s, post, LEFT, LEFT_GROUND, kind);
    }
    for (s = g->paint.section; s != g->paint.current; s--) {
        if (g->sections[s].colour & 0x80 || g->sections[s].colour == 3) continue;
        draw_edge(g, g->sections[s].line[post], g->paint.trim);
    }
}

/* renderLeftRoadEdge and renderRightRoadEdge */
static void road_edge(game_state *g, int line, int from)
{
    for (; from != g->paint.current; from--)
        if (!(g->sections[from].colour & 0x80)) draw_edge(g, g->sections[from].line[line], g->sections[from].colour);
}

/* renderLeftTrackSidePanel and renderRightTrackSidePanel */
static void far_side(game_state *g, int kind)
{
    const road_section *s;

    s = &g->sections[g->paint.section];
    if (kind == LEFT_SIDE) {
        quad(g, s->line[RIGHT_GROUND], s[-1].line[RIGHT_POST], s->line[RIGHT], s->line[RIGHT_POST],
             side_colour(g, g->paint.section));
    } else {
        quad(g, s->line[LEFT_GROUND], s->line[LEFT_POST], s->line[LEFT], s[-1].line[LEFT_POST],
             side_colour(g, g->paint.section));
    }
}

/* ---- The opponent's car ---- */

/* renderOpponentCar, once the road behind it is drawn */
static void opponent(game_state *g)
{
    static const uint8_t parts[][5] = {
        { 24, 25, 26, 27, BLACK }, { 28, 29, 30, 31, BLACK },
        { 8, 14, 4, 12, 12 }, { 6, 15, 10, 13, 12 }, { 4, 5, 6, 7, 10 },
        { 14, 9, 15, 5, 15 }, { 12, 7, 13, 11, 9 },
        { 16, 17, 18, 19, BLACK }, { 20, 21, 22, 23, BLACK },
    };
    const uint32_t *line;
    int             i;

    if (g->paint.current > g->opponent_section) return;
    g->opponent_section = -1;
    if (NEGATIVE(g->opponentAheadFlag) || g->opponentDistance < 10) return;
    if (g->opponentDistance >= 0xc80 && g->opponentDistance < 0x8000) return;
    build_opponent(g);
    line = g->opponent_lines;
    g->paint.is_car = 1;
    if (!g->curveSmoothingFlag && g->opponentLateralPosition >= 0x1c && g->opponentLateralPosition <= 0xe4)
        quad(g, line[32], line[33], line[34], line[35], 5);        /* its shadow */
    for (i = 0; i < (int) (sizeof(parts) / sizeof(*parts)); i++)
        quad(g, line[parts[i][0]], line[parts[i][1]], line[parts[i][2]], line[parts[i][3]], parts[i][4]);
    g->paint.is_car = 0;
}

/* ---- The view ---- */

/* renderTrackFar */
static void far_road(game_state *g)
{
    int first;

    first = g->renderingOrderMode && g->offsetFromRoadCenter < 0 ? LEFT_SIDE : RIGHT_SIDE;
    for (g->paint.section = g->section_count - 1; g->paint.section >= g->far_section; g->paint.section--) {
        g->paint.current = g->paint.section - 1;
        far_side(g, first);
        if (!g->renderingOrderMode) far_side(g, LEFT_SIDE);
        surface(g);
        opponent(g);
        if (g->renderingOrderMode) far_side(g, first ^ LEFT_SIDE ^ RIGHT_SIDE);
    }
}

/* renderTrackNear */
static void near_road(game_state *g, int lowest)
{
    int is_left;

    is_left = g->offsetFromRoadCenter < 0;
    g->paint.section = g->far_section - 1;
    if (g->paint.section < 2) return;
    for (; g->paint.section > 0; g->paint.section = g->paint.current) {
        g->paint.current = g->paint.section - 1;
        while (g->paint.current > 0 && g->sections[g->paint.current].flags & 0x80) g->paint.current--;
        if (g->paint.current < lowest) return;
        if (!g->renderingOrderMode) {
            side(g, RIGHT_SIDE);
            side(g, LEFT_SIDE);
            surface(g);
            road_edge(g, LEFT, g->paint.section);
            road_edge(g, RIGHT, g->paint.section);
            opponent(g);
            continue;
        }
        side(g, is_left ? LEFT_SIDE : RIGHT_SIDE);
        surface(g);
        road_edge(g, is_left ? RIGHT : LEFT, g->paint.section);
        opponent(g);
        side(g, is_left ? RIGHT_SIDE : LEFT_SIDE);
        road_edge(g, is_left ? LEFT : RIGHT, g->raceStartTimer ? g->paint.section : g->paint.barrier);
    }
}

/* renderHorizon */
static void horizon(game_state *g)
{
    const int16_t *line;
    uint32_t      *row;
    int            i, y, is_right;

    for (i = 2; i < 4; i++) {
        g->coordinateLookupTable[i] = i == 2 ? -0x500 : 0x500;
        g->transformedVertexBounds[i] = W(-(g->viewportCenterY >> 3) - 8);
        roll_point(g, i);
    }
    line = LINE_AT(g, draw_line(g, 2, 3, 1));
    if ((unsigned) line[0] > VIEW_HEIGHT || (unsigned) line[1] > VIEW_HEIGHT) return;
    set_colour(g, GROUND);
    fill_rows(g, line[1], VIEW_HEIGHT);
    set_colour(g, SKY);
    fill_rows(g, 0, line[1]);
    is_right = W(g->transformedVertexBounds[3] - g->transformedVertexBounds[2]) >= 0;
    y = line[0];
    row = g->paint.view + (y - 1) * ROW_WORDS;
    for (line += 4; y > 0 && *line >= 0; line++, y--, row -= ROW_WORDS) {
        if (is_right) span(g, row, *line, VIEW_WIDTH);
        else span(g, row, 0, *line);
    }
}

#define MOUNTAINS 0x5b388               /* trackMountainCountsAnglesAndIndices */

/* mountainSilhouetteTable: a shape, and the numbers to fill in where it has none */
#define SHAPE(shape, data) { 0x ## shape, 0x ## data }
static const uint32_t silhouettes[][2] = {
    SHAPE(5b09e, 5b18a), SHAPE(5b09e, 5b194), SHAPE(5b09e, 5b19e), SHAPE(5b09e, 5b1a8), SHAPE(5b09e, 5b1b2),
    SHAPE(5b09e, 5b1bc), SHAPE(5b09e, 5b1c6), SHAPE(5b09e, 5b1d0), SHAPE(5b09e, 5b1da), SHAPE(5b09e, 5b1e4),
    SHAPE(5b09e, 5b1ee), SHAPE(5b09e, 5b1f8), SHAPE(5b09e, 5b202), SHAPE(5b09e, 5b20c), SHAPE(5b0c0, 5b202),
    SHAPE(5b0c0, 5b20c), SHAPE(5b0e8, 5b236), SHAPE(5b0e8, 5b248), SHAPE(5b0e8, 5b25a), SHAPE(5b0e8, 5b26c),
    SHAPE(5b132, 5b27e), SHAPE(5b132, 5b28c), SHAPE(5b132, 5b29a), SHAPE(5b132, 5b2a8), SHAPE(5b168, 5b18a),
};

static int next_word(const uint8_t **p)
{
    *p += 2;
    return W((*p)[-2] << 8 | (*p)[-1]);
}

/* The next word of a shape, or of its data if that is negative. */
static int shape_word(const uint8_t **shape, const uint8_t **data)
{
    int v;

    v = next_word(shape);
    return v < 0 ? next_word(data) : v;
}

static void mountain(game_state *g, const uint8_t *shape, const uint8_t *data, int x, int y)
{
    uint32_t lines[32], side[4], common;
    int      i, k, count, colour, sides;

    count = next_word(&shape);
    for (i = 0; i < count; i++) {
        g->coordinateLookupTable[i] = W(shape_word(&shape, &data) + x);
        g->transformedVertexBounds[i] = W(y - shape_word(&shape, &data));
    }
    for (i = 0; i < count; i++) roll_point(g, i);
    count = *shape++;
    for (i = 0; i < count; i++, shape += 2) lines[i] = draw_line(g, shape[0] / 2, shape[1] / 2, 0);
    for (count = *shape++; count > 0; count--) {
        colour = *shape++;
        sides = *shape++;
        common = ~0u;
        for (k = 0; k < sides; k++) {
            side[k] = lines[*shape++ / 4];
            common &= side[k];
            if (side[k] == NO_LINE) return;     /* no room for more lines */
        }
        if (common & OUTCODES) continue;
        set_colour(g, colour);
        if (sides == 3) fill_triangle(g, LINE_AT(g, side[0]), LINE_AT(g, side[1]), LINE_AT(g, side[2]));
        else fill_quad(g, LINE_AT(g, side[0]), LINE_AT(g, side[1]), LINE_AT(g, side[2]), LINE_AT(g, side[3]));
    }
}

/* renderMountainHorizon */
static void mountains(game_state *g)
{
    const uint8_t  *p;
    const uint32_t *silhouette;
    int             i, angle;

    p = game_data + MOUNTAINS;
    for (i = *p++ - 1; i >= 0; i--) {
        angle = LOW(p[i * 2] - HIGH(g->cameraAngle[1]) + 0x1c);
        if (angle >= 0x2c) continue;
        silhouette = silhouettes[p[i * 2 + 1]];
        mountain(g, game_data + silhouette[0], game_data + silhouette[1],
                 W((angle - 0x1c) * 256 - (g->cameraAngle[1] & 0xfe)) >> 3, W(-(g->viewportCenterY >> 3)));
    }
}

void paint_scene(game_state *g, uint32_t *view)
{
    g->paint.view = view;
    g->paint.trim = g->currentPlayerContext ? 0 : 9;
    g->paint.side = g->currentPlayerContext ? 8 : 10;
    horizon(g);
    mountains(g);
    far_road(g);
    near_road(g, 0);
}

void paint_preview_segment(game_state *g, uint32_t *view)
{
    g->paint.view = view;
    g->paint.trim = g->currentPlayerContext ? 8 : 9;
    g->paint.side = g->currentPlayerContext ? 4 : 10;
    g->paint.is_plain = !(g->segmentSteeringFlags & 0xc0) && !(g->trackHeightDifference & 0x40);
    near_road(g, FIRST_PREVIEW_SECTION);
    g->paint.is_plain = 0;
}
