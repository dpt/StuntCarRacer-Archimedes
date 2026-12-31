/*
 * The geometry of the road for one picture. Comments give the original names.
 *
 * Points are numbered as in the original's arrays, divided by two: each
 * cross-section has a left and a right point, and the points on the ground
 * below them are GROUND later. trackSegmentData holds the heights, where a
 * negative one means no point; coordinateLookupTable and
 * transformedVertexBounds hold x and y in the view.
 */
#include "maths.h"
#include "opponent.h"
#include "position.h"
#include "scene.h"
#include "state.h"
#include "track.h"

#define HEIGHT       g->trackSegmentData
#define VIEW_X       g->coordinateLookupTable
#define VIEW_Y       g->transformedVertexBounds
#define GROUND       60
#define LAST_X       120                /* transformedCoordinates1 and 2 */
#define GROUND_LEVEL 0x200
#define NONE         (-0x8000)
#define SQUARE       0x800

#define DEPTH_OVERRIDES 0x57730         /* trackSpecificRenderDepthOverrides */

/* ---- Points ---- */

static void place_x(game_state *g, int point, int x, int y)
{
    polar direction;

    if (g->scene.is_preview) {          /* half the size, and flatter */
        y >>= 1;
        g->scene.depth = W(y + 0x3100);
        direction = angle_of(x >> 1, W((y >> 1) + 0x4900));
    } else {
        direction = angle_of(x, y);
        g->scene.depth = magnitude(x, y, direction.ratio);
    }
    VIEW_X[point] = W(direction.angle - g->cameraYawPerspectiveOffset) >> 3;
}

static void place_y(game_state *g, int point, int height)
{
    VIEW_Y[point] = W(angle_of(height, g->scene.depth).angle - g->viewportCenterY) >> 3;
}

/* transformCoordinate */
static void place_height(game_state *g, int point)
{
    int height;

    height = W(g->cameraHeightBaseline - HEIGHT[point]) >> 2;
    place_y(g, point, g->scene.is_preview ? scale(height, 0x4c1b) : height);
}

/* applyScreenSpaceRotation: roll the view. */
void roll_point(game_state *g, int point)
{
    int x, y;

    x = VIEW_X[point];
    y = VIEW_Y[point];
    VIEW_X[point] = W((W(scale(x, g->matrix[17]) + scale(y, g->matrix[16])) >> 2) + VIEW_WIDTH / 2);
    VIEW_Y[point] = W((W(scale(y, g->matrix[17]) - scale(x, g->matrix[16])) >> 2) + VIEW_HEIGHT / 2);
}

/* ---- Lines ---- */

enum { BELOW = 1, ABOVE = 2, RIGHT_OF = 4, LEFT_OF = 8 };

static int outcode_x(int x)
{
    return (unsigned) x < VIEW_WIDTH ? 0 : x < 0 ? LEFT_OF : RIGHT_OF;
}

static int outcode_y(int y)
{
    return (unsigned) y < VIEW_HEIGHT ? 0 : y < 0 ? ABOVE : BELOW;
}

static int limited(int v, int limit)
{
    return v < 0 ? 0 : v > limit ? limit : v;
}

/* How far a line goes in one direction while it goes distance in the other. */
static int part(int distance, int run, int rise)
{
    run = absolute(run);
    rise = absolute(rise);
    if (run == rise) return distance;
    if (run > rise) return ((unsigned) rise << 16) / run * distance >> 16;
    if (distance >= run) return rise;
    return ((unsigned) distance << 16) / run * rise >> 16;
}

/* Move an end that is above or below the view to its edge; returns its x. */
static int clip_y(int *y, int across, int down, int x)
{
    int v, opposite;

    opposite = (across ^ down) < 0;
    if (*y < 0) {
        v = part(W(-*y), down, across);
        *y = 0;
    } else {
        v = part(*y - VIEW_HEIGHT, down, across);
        *y = VIEW_HEIGHT;
        opposite = !opposite;
    }
    return W(opposite ? x - v : x + v);
}

static int clip_x(int *x, int across, int down, int y)
{
    int v, opposite;

    opposite = (across ^ down) < 0;
    if (*x < 0) {
        v = part(W(-*x), across, down);
        *x = 0;
    } else {
        v = part(*x - VIEW_WIDTH, across, down);
        *x = VIEW_WIDTH;
        opposite = !opposite;
    }
    return W(opposite ? y - v : y + v);
}

/* outputClippedLine: a line wholly outside becomes one along the edge. */
static uint32_t outside_line(game_state *g, int16_t *line, int outcode, int x1, int y1, int x2, int y2)
{
    int16_t *p;
    int      x, n;

    line[2] = limited(x1, VIEW_WIDTH);
    line[3] = limited(x2, VIEW_WIDTH);
    p = line + 4;
    if (outcode & BELOW) {
        line[0] = line[1] = VIEW_HEIGHT;
    } else if (outcode & ABOVE) {
        line[0] = line[1] = 0;
    } else {
        line[0] = limited(y1, VIEW_HEIGHT);
        line[1] = limited(y2, VIEW_HEIGHT);
        x = outcode & RIGHT_OF ? VIEW_WIDTH : 0;
        for (n = line[0] - line[1]; n > 0; n--) *p++ = x;
    }
    *p++ = LINE_END;
    g->line_end = p - g->line_buffer;
    return (uint32_t) (LINE_OUTSIDE | outcode) << 24;
}

/*
 * drawClippedLine: list the x on each row of the line between two points.
 * Where a line leaves by the side, the rows beyond follow the edge of the
 * view, unless whole_height (lineDrawingModeFlag) is set.
 */
uint32_t draw_line(game_state *g, int from, int to, int whole_height)
{
    int16_t *line, *p;
    uint32_t result;
    int      x1, y1, x2, y2, code1, code2, old, swap, tail, tail_x, across, down, step, error;

    if (g->line_end >= LINE_WORDS && !whole_height) return NO_LINE;
    result = g->line_end;
    line = g->line_buffer + g->line_end;
    p = line + 4;
    x1 = VIEW_X[from];
    y1 = VIEW_Y[from];
    x2 = VIEW_X[to];
    y2 = VIEW_Y[to];
    if (y1 < y2) {
        swap = y1; y1 = y2; y2 = swap;
        swap = x1; x1 = x2; x2 = swap;
        result |= (uint32_t) LINE_SWAPPED << 24;
    }
    code1 = outcode_x(x1) | outcode_y(y1);
    code2 = outcode_x(x2) | outcode_y(y2);
    if (code1 & code2) return result | outside_line(g, line, code1 & code2, x1, y1, x2, y2);
    if (code1 & (ABOVE | BELOW)) {
        x1 = clip_y(&y1, W(x2 - x1), W(y2 - y1), x1);
        code1 = outcode_x(x1);
        if (code1 & code2) return result | outside_line(g, line, code1 & code2, x1, y1, x2, y2);
    }
    if (code2 & (ABOVE | BELOW)) {
        x2 = clip_y(&y2, W(x2 - x1), W(y2 - y1), x2);
        code2 = outcode_x(x2);
        if (code1 & code2) return result | outside_line(g, line, code1 & code2, x1, y1, x2, y2);
    }
    line[0] = y1;
    line[1] = y2;
    tail = tail_x = 0;
    if (code1) {
        old = y1;
        y1 = clip_x(&x1, W(x2 - x1), W(y2 - y1), y1);
        if (whole_height) line[0] = y1;
        else for (; old > y1; old--) *p++ = x1;
    }
    if (code2) {
        old = y2;
        y2 = clip_x(&x2, W(x2 - x1), W(y2 - y1), y2);
        if (whole_height) line[1] = y2;
        else tail = y2 - old;
        tail_x = x2;
    }
    line[2] = x1;
    line[3] = x2;

    down = W(y1 - y2);
    across = W(x2 - x1);
    step = across < 0 ? -1 : 1;
    across = absolute(across);
    if (across >= down) {
        for (error = -1 - (across >> 1); x1 != x2; ) {
            x1 += step;
            error += down;
            if (error >= 0) {
                error -= across;
                *p++ = x1;
            }
        }
    } else {
        for (error = -1 - (down >> 1); y1 != y2; y1--) {
            *p++ = x1;
            error += across;
            if (error >= 0) {
                error -= down;
                x1 += step;
            }
        }
    }
    for (; tail > 0; tail--) *p++ = tail_x;
    *p++ = LINE_END;
    g->line_end = p - g->line_buffer;
    return result;
}

static uint32_t line_between(game_state *g, int from, int to)
{
    return HEIGHT[from] < 0 || HEIGHT[to] < 0 ? NO_LINE : draw_line(g, from, to, 0);
}

/* ---- The segments near the car ---- */

/*
 * setupTrackGeometryForFrame2: the heights of the cross-sections from start.
 * Those beyond the limit of the view are left out unless the track marks them.
 */
static void load_heights(game_state *g, int start, int third_segment)
{
    int limit, last, i, point, height, previous;

    limit = W(0x2e - g->visibilityAccumulator);
    limit = limit < 0 ? 0 : LOW(limit);
    g->visibilityAccumulator = (g->visibilityAccumulator + g->trackModeParameter) & 0xffff;
    last = g->maxSegmentIndex >> 1;
    g->segmentProcessedFlags[last * 4] = g->currentSegmentIndex == g->lapApproachSegment;
    for (i = start; i <= last; i++) {
        point = i * 2;
        if (segment_point_is_kept(g, i)) {
            g->segmentProcessedFlags[i * 4] = 0;
        } else if (i && i < last && i >= limit) {
            HEIGHT[point] = HEIGHT[point + 1] = NONE;
            continue;
        }
        height = HEIGHT[point] = W(raw_point(g, i * 2) + g->segmentBezierOffset1);
        HEIGHT[point + 1] = W(raw_point(g, i * 2 + 1) + g->segmentBezierOffset2);
        if (i == 0 || NEGATIVE(g->segmentProcessedFlags[i * 4])) continue;
        previous = HEIGHT[point - 2];
        if (previous < 0) {
            if (!third_segment) continue;
            previous = W(raw_point(g, i * 2 - 2) + g->segmentBezierOffset1);
        }
        if (absolute(W(height - previous)) >= 0x280) g->segmentProcessedFlags[i * 4] |= 0x20;
    }
    if (!segment_point_is_kept(g, last)) return;
    g->segmentProcessedFlags[last * 4] = 0x80;
    if (g->trackModeParameter >= limit) HEIGHT[last * 2] = HEIGHT[last * 2 + 1] = NONE;
}

/* The place in the track data of a point on the edge of the road. */
static const uint8_t *edge_point(game_state *g, int point)
{
    const uint8_t *p;
    int            offset;

    p = geometry(g->geometryDatabaseOffset);
    offset = p[0] + 7;
    if (g->reverseDirectionFlag) offset += (g->trackSegmentLimit - 1) * 4 - point * 4;
    else offset += point * 4;
    return p + LOW(offset);
}

/*
 * checkTrackEdgeVisibility: the wall below an edge is seen when the road
 * bends away from it. Then the point below is needed as well.
 */
static void add_ground_point(game_state *g, int point, const int *previous)
{
    int side, before, bend;

    side = point & 1;
    before = previous[side];
    if (before < 0) {
        if (!g->scene.is_preview && (!g->offRoadSideFlags || ((g->offRoadSideFlags ^ point << 1) & 2))) return;
    } else {
        if (before < 2 && !g->scene.is_preview) before = LAST_X + side;
        bend = side ? W(VIEW_X[point] - VIEW_X[before]) : W(VIEW_X[before] - VIEW_X[point]);
        if (bend < 0) return;
    }
    HEIGHT[GROUND + point] = GROUND_LEVEL;
    VIEW_X[GROUND + point] = VIEW_X[point];
    place_height(g, GROUND + point);
    roll_point(g, GROUND + point);
}

/* transformTrackSegmentCoordinates */
static void place_segment(game_state *g, int start, int *previous, int third_segment)
{
    const uint8_t *p;
    int            first, limit, point, x, y;

    load_segment_configuration(g, g->currentSegmentIndex);
    transform_segment(g, g->currentSegmentIndex);
    g->trackHeightDifference = LOW(g->cameraRotationFlags - g->segmentSlopeFlags);
    load_heights(g, start, third_segment);
    first = g->renderingLoopIndex >> 1;
    limit = g->trackSegmentLimit;
    if (first) {
        g->scene.near_height[0] = HEIGHT[first - 2];
        g->scene.near_height[1] = HEIGHT[first - 1];
    }
    for (point = start * 2; point < limit; point++) {
        if (HEIGHT[point] < 0) continue;
        HEIGHT[GROUND + point] = NONE;
        if (point < first) {
            HEIGHT[point] = NONE;
            continue;
        }
        p = edge_point(g, point);
        centre_transform(g, word_at(p), word_at(p + 2), &x, &y);
        place_x(g, point, x, y);
        place_height(g, point);
        if (g->offTrackStateFlags & 0x40 && absolute(VIEW_X[point]) >= 0xc00) HEIGHT[point] = NONE;
        else add_ground_point(g, point, previous);
        previous[point & 1] = point;
    }
    x = VIEW_X[previous[0] < 0 ? 0x40 : previous[0]];
    VIEW_X[LAST_X + 1] = VIEW_X[previous[1] < 0 ? 0x40 : previous[1]];
    VIEW_X[LAST_X] = x;
    for (point = start * 2; point < limit; point++) if (HEIGHT[point] >= 0) roll_point(g, point);
    g->scene.last_point = previous[0];
}

/* processTrackVertexWithCharacteristics */
static void place_ground_point(game_state *g, int point)
{
    HEIGHT[GROUND + point] = GROUND_LEVEL;
    find_road_edges(g, point >> 1);
    place_x(g, GROUND + point, g->trackCoordinatesX[point & 1], g->trackCoordinatesY[point & 1]);
    place_height(g, GROUND + point);
    roll_point(g, GROUND + point);
}

/*
 * processTrackSurfaceVisibility: along one edge, from far to near, add the
 * ground point that each stretch of wall needs at its near end.
 */
static void close_walls(game_state *g, int point)
{
    int first, side, needed, in_wall;

    first = g->renderingLoopIndex >> 1;
    side = point & 1;
    in_wall = 0;
    if (HEIGHT[point] >= 0) {
        if (HEIGHT[GROUND + point] >= 0) {
            in_wall = 1;
        } else {
            if (point - side == first) needed = g->offRoadSideFlags && ((g->offsetFromRoadCenter >> 14 ^ point << 1) & 2);
            else needed = g->far_points[g->far_start[g->currentSegmentIndex]] & (side ? 0x4000 : 0x8000);
            if (needed) goto add;
        }
    }
    for (;;) {
        point -= 2;
        if (point < 0) return;
        if (HEIGHT[point] < 0) continue;
        if (!in_wall) {
            if (HEIGHT[GROUND + point] < 0) continue;
            g->segmentProcessedFlags[(point >> 1) * 4] |= 0x40;
            in_wall = 1;
            continue;
        }
        if (HEIGHT[GROUND + point] >= 0) continue;
        if (point < first) return;
add:
        place_ground_point(g, point);
        g->segmentProcessedFlags[(point >> 1) * 4] |= 0x40;
        point -= 2;
        if (point < 0) break;
        /* As after a stretch of no wall, but this point is the next to look at. */
        in_wall = 0;
        point += 2;
    }
    /* The wall goes on in the segment before, whose last post was not listed. */
    if (g->section_count > 1)
        g->sections[g->section_count - 1].line[side ? RIGHT_POST : LEFT_POST] = draw_line(g, GROUND + side, side, 0);
}

/* processTrackVisibility */
static void place_walls(game_state *g)
{
    close_walls(g, g->trackSegmentLimit - 2);
    close_walls(g, g->trackSegmentLimit - 1);
}

/* renderBarrierPost: the road from the cross-section behind the car to the first. */
static uint32_t near_line(game_state *g, int point)
{
    int side, fraction, x, y, dx, dy;

    if (point >= GROUND && HEIGHT[point] < 0) return NO_LINE;
    if (outcode_x(VIEW_X[point]) || outcode_y(VIEW_Y[point])) return NO_LINE;

    side = point & 1;
    fraction = LOW(g->trackProgressionOffset);
    find_road_edges(g, HIGH(g->trackProgressionOffset));
    interpolate_point(g, 4, side, side + 2, fraction, 0);
    if (point >= GROUND) HEIGHT[point - 2] = GROUND_LEVEL;
    else HEIGHT[point - 2] = W(g->scene.near_height[side]
                               + scale(W(HEIGHT[point] - g->scene.near_height[side]), fraction << 7));
    point -= 2;
    place_x(g, point, g->trackCoordinatesX[4], g->trackCoordinatesY[4]);
    place_height(g, point);
    if (HEIGHT[point] >= 0) roll_point(g, point);

    /* Make it leave the view. */
    x = VIEW_X[point];
    y = VIEW_Y[point];
    dx = W(x - VIEW_X[point + 2]);
    dy = W(y - VIEW_Y[point + 2]);
    if (!dx && !dy) dy = 1;
    while (!outcode_x(x) && !outcode_y(y)) {
        x = W(x + dx);
        y = W(y + dy);
    }
    VIEW_X[point] = x;
    VIEW_Y[point] = y;
    return draw_line(g, point + 2, point, 0);
}

/* processRenderData */
static void add_near_lines(game_state *g)
{
    int first;

    first = g->renderingLoopIndex >> 1;
    g->sections[1].line[LEFT] = first ? near_line(g, first) : NO_LINE;
    g->sections[1].line[RIGHT] = first ? near_line(g, first + 1) : NO_LINE;
    g->sections[1].line[LEFT_GROUND] = first ? near_line(g, GROUND + first) : NO_LINE;
    g->sections[1].line[RIGHT_GROUND] = first ? near_line(g, GROUND + first + 1) : NO_LINE;
}

/* calculateRenderDepth: the opponent is drawn after this section. */
static void place_opponent_in_queue(game_state *g)
{
    g->opponent_section = g->section_count - 1;
    if (g->minBoundaryDistance >= -0x100 && !(g->sections[g->opponent_section].flags & 0x20)) g->opponent_section--;
}

/* adjustCoordinateBoundsFromCenter: lower the points far to either side. */
static void bend_down(game_state *g, int point)
{
    int i, over;

    for (i = 0; i < 2; i++) {
        over = absolute(W(VIEW_X[point + i] - VIEW_WIDTH / 2)) - 0xa0;
        if (over >= 0) VIEW_Y[point + i] = W(VIEW_Y[point + i] + (over >> 3));
    }
}

static int road_colour(game_state *g, int alternate)
{
    int distance;

    distance = (int8_t) g->segmentDepthCounter;
    if (distance >= 0x2c) return 0x8b;
    if (alternate) return 3;
    return distance < 0x26 ? 9 : distance < 0x2a ? 10 : 11;
}

/* The four long edges; the original does each of these with its own code. */
static void add_edges(game_state *g, road_section *s, int point, int previous)
{
    s->line[LEFT] = line_between(g, point, previous);
    s->line[RIGHT] = line_between(g, point + 1, previous + 1);
    s->line[LEFT_GROUND] = line_between(g, GROUND + point, GROUND + previous);
    s->line[RIGHT_GROUND] = line_between(g, GROUND + point + 1, GROUND + previous + 1);
}

/* drawTrackSegmentWireframe, first part */
static void add_posts(game_state *g, road_section *s, int point)
{
    s->line[LEFT_POST] = line_between(g, point, GROUND + point);
    s->line[RIGHT_POST] = line_between(g, GROUND + point + 1, point + 1);
}

/*
 * generateTrackEdgeLines, and processTrackSegments if is_first: that one has
 * its edges already, from add_near_lines().
 */
static void add_sections(game_state *g, int point, int is_first)
{
    road_section *s;
    int           previous, alternate, flags;

    g->scene.opponent_point = 0x7f;
    if (g->opponentRearSegment == g->currentSegmentIndex)
        g->scene.opponent_point = LOW(HIGH(g->opponentRearDistance) << 2) >> 1;
    if (!is_first && !g->scene.opponent_point) {
        g->scene.opponent_point = 0x7f;
        place_opponent_in_queue(g);
    }
    previous = 0;
    for (; is_first || point < g->trackSegmentLimit; point += 2) {
        if (is_first || HEIGHT[point] >= 0) {
            s = &g->sections[g->section_count];
            alternate = (g->segmentAlternateFlag ^ point) & 2;
            flags = g->segmentProcessedFlags[point * 2];
            if (!is_first || !g->scene.is_preview) bend_down(g, point);
            if (!is_first) add_edges(g, s, point, previous);
            is_first = 0;
            if (alternate && (flags & 0xc0) == 0x80) s->line[LEFT_POST] = s->line[RIGHT_POST] = NO_LINE;
            else add_posts(g, s, point);
            s->line[CROSS] = NEGATIVE(flags) ? NO_LINE : line_between(g, point + 1, point);
            s->segment = g->currentSegmentIndex;
            s->colour = road_colour(g, alternate);
            s->flags = flags;
            s->steering = g->segmentSteeringFlags;
            previous = point;
            if (++g->section_count >= LAST_SECTION) return;
        }
        g->segmentProcessedFlags[point * 2] = 0x80;
        if (point >= g->scene.opponent_point) {
            g->scene.opponent_point = 0x7f;
            place_opponent_in_queue(g);
        }
        g->segmentDepthCounter = LOW(g->segmentDepthCounter + 1);
    }
}

/* shiftCoordinateArrays: the last cross-section becomes the next segment's first. */
static void keep_last_points(game_state *g, int *previous)
{
    int from, i;

    from = g->scene.last_point < 0 ? g->trackSegmentLimit - 2 : g->scene.last_point;
    for (i = 0; i < 2; i++) {
        VIEW_X[i] = VIEW_X[from + i];
        VIEW_Y[i] = VIEW_Y[from + i];
        HEIGHT[i] = HEIGHT[from + i];
        VIEW_X[GROUND + i] = VIEW_X[GROUND + from + i];
        VIEW_Y[GROUND + i] = VIEW_Y[GROUND + from + i];
        HEIGHT[GROUND + i] = HEIGHT[GROUND + from + i];
        previous[i] = i;
    }
    advance_segment(g);
}

/* ---- The rest of the road ---- */

/*
 * generateTrackSegmentData: the cross-sections used in the distance. A
 * straight needs only those where the slope changes. Each has a word with the
 * segment and flags, then x, y and height for its left and right points.
 */
void build_far_points(game_state *g)
{
    const uint8_t *p, *overrides;
    int            i, segment, limit, last, flags, visible, bend, side, x, y;
    int16_t       *out;

    for (i = 0; i < (int) sizeof(g->render_depth); i++) g->render_depth[i] = 0x78;
    overrides = game_data + DEPTH_OVERRIDES + g->currentTrackID * 8;
    for (i = 0; i < 4 && !NEGATIVE(overrides[i * 2]); i++) g->render_depth[overrides[i * 2]] = overrides[i * 2 + 1];

    out = g->far_points;
    for (segment = 0; segment < g->numTrackSegments; segment++) {
        g->far_start[segment] = out - g->far_points;
        g->currentSegmentIndex = segment;
        advance_segment(g);
        load_segment_configuration(g, g->currentSegmentIndex);
        visible = 0;
        if (NEGATIVE(g->segmentSteeringFlags))
            visible = g->trackDirectionInversionFlag != g->reverseDirectionFlag ? 0x8000 : 0x4000;
        g->currentSegmentIndex = segment;
        load_segment_configuration(g, segment);
        g->visibilityAccumulator = 0;
        g->trackHeightDifference = LOW(-g->segmentSlopeFlags);
        load_heights(g, 0, 0);
        limit = g->trackSegmentLimit >> 1;
        last = g->maxSegmentIndex >> 1;
        for (i = 0; i < limit; i++) {
            flags = g->segmentProcessedFlags[i * 4];
            if (NEGATIVE(flags)) continue;
            g->segmentProcessedFlags[i * 4] = 0x80;
            if (i == 0) continue;
            if (i < last && !(NEGATIVE(g->segmentProcessedFlags[last * 4]) && i == last - 1)
                && !NEGATIVE(g->segmentSteeringFlags)
                && !(g->segmentGeometryIndices[segment] == 0x25 && i == 6)) {
                bend = (HEIGHT[i * 2] & 0xffff) >> 1;
                bend -= ((HEIGHT[i * 2 - 2] + HEIGHT[i * 2 + 2]) & 0xffff) >> 2;
                if (absolute(W(bend)) < 0x50) continue;
            }
            flags = (flags & 0x3f) << 8 | segment;
            if (!NEGATIVE(g->segmentSteeringFlags)) flags |= visible;
            *out++ = flags;
            for (side = 0; side < 2; side++) {
                p = edge_point(g, i * 2 + side);
                centre_transform(g, word_at(p), word_at(p + 2), &x, &y);
                *out++ = x;
                *out++ = y;
                *out++ = HEIGHT[i * 2 + side];
            }
        }
    }
    g->far_end = out - g->far_points;
}

/* Turn a point in a segment to the view's direction, at half the scale. */
static void place_far_x(game_state *g, int point, int a, int b)
{
    int x, y;

    switch (g->cameraRotationFlags) {
    case 0x00: x = a;          y = b;          break;
    case 0x40: x = SQUARE - b; y = a;          break;
    case 0x80: x = SQUARE - a; y = SQUARE - b; break;
    default:   x = b;          y = SQUARE - a; break;
    }
    /* g->baseCoordinateX and Y would overflow for the most distant squares. */
    x = (W(x) >> 1) + g->square_x * (SQUARE / 2) + (W(g->cameraGridOffsetXHigh << 8 | LOW(g->baseCoordinateX)) >> 1);
    y = (W(y) >> 1) + g->square_z * (SQUARE / 2) + (W(g->cameraGridOffsetZHigh << 8 | LOW(g->baseCoordinateY)) >> 1);
    place_x(g, point, W(x), W(y));
}

/* transformCoordinates and drawTrackLines, from the current segment on. */
static void add_far_sections(game_state *g)
{
    uint16_t        words[GROUND / 2];  /* segmentRenderBuffer */
    const int16_t  *in;
    road_section   *s;
    int             last_x[2], point, end, side, x, seen, found;

    in = g->far_points + g->far_start[g->currentSegmentIndex];
    last_x[0] = VIEW_X[LAST_X];
    last_x[1] = VIEW_X[LAST_X + 1];
    for (point = 2; ; ) {
        words[point >> 1] = *in++;
        g->currentSegmentIndex = LOW(words[point >> 1]);
        transform_segment(g, g->currentSegmentIndex);
        for (side = 0; side < 2; side++, point++) {
            place_far_x(g, point, in[0], in[1]);
            HEIGHT[point] = in[2];
            in += 3;
            place_y(g, point, W(g->cameraHeightBaseline - HEIGHT[point]) >> 3);
            x = VIEW_X[point];
            seen = side ? x > last_x[1] : x < last_x[0];
            if (x == last_x[side] && g->offRoadSideFlags) seen = 1;
            if (words[point >> 1] & (side ? 0x4000 : 0x8000)) seen = 1;
            last_x[side] = x;
            if (seen) {
                HEIGHT[GROUND + point] = GROUND_LEVEL;
                VIEW_X[GROUND + point] = x;
                place_y(g, GROUND + point, W(g->cameraHeightBaseline - GROUND_LEVEL) >> 3);
                roll_point(g, GROUND + point);
            } else {
                HEIGHT[GROUND + point] = NONE;
            }
            roll_point(g, point);
        }
        if (in >= g->far_points + g->far_end) in = g->far_points;

        /* Stop where the road leaves the view. */
        if (point * 2 >= g->render_depth[g->currentSegmentIndex]) break;
        if (!outcode_x(VIEW_X[point - 2]) || !outcode_x(VIEW_X[point - 1])) continue;
        side = HEIGHT[GROUND + point - 2] >= 0 ? 2 : 1;
        if (HEIGHT[GROUND + point - side] < 0 || outcode_x(VIEW_X[GROUND + point - side])) break;
    }

    end = point;
    found = 0;
    for (point = 2; point < end && g->section_count < LAST_SECTION; point += 2) {
        s = &g->sections[g->section_count];
        add_edges(g, s, point, point - 2);
        add_posts(g, s, point);
        s->line[CROSS] = line_between(g, point + 1, point);
        s->segment = LOW(words[point >> 1]);
        s->flags = words[point >> 1] >> 8;
        g->section_count++;
        if (!found && s->segment == g->opponentRearSegment) {
            place_opponent_in_queue(g);
            found = 1;
        }
    }
}

/* processGameFrame, from setupRendering as far as drawTrackLines */
void build_scene(game_state *g)
{
    int previous[2], i;

    g->line_end = 0;
    g->section_count = 1;
    g->opponent_section = -1;
    for (i = 0; i < LINES; i++) g->sections[0].line[i] = NO_LINE;
    g->sections[0].flags = 0;

    previous[0] = previous[1] = -1;
    g->currentSegmentIndex = g->playerSegmentIndex;
    if (g->trackProgressionOffset < 0) {
        advance_segment(g);
        g->trackProgressionOffset = LOW(g->trackProgressionOffset);
    }
    if (!HIGH(g->trackProgressionOffset)) {
        retreat_segment(g);
        if (g->currentSegmentIndex == g->opponentRearSegment) g->opponent_section = 0;
        advance_segment(g);
    }

    place_segment(g, 0, previous, 0);
    place_walls(g);
    add_near_lines(g);
    i = g->renderingLoopIndex >> 1;
    if (i) g->segmentDepthCounter = LOW(g->segmentDepthCounter + (i >> 1) - 1);
    for (previous[0] = 0; previous[0] < i; previous[0] += 2) g->segmentProcessedFlags[previous[0] * 2] = 0x80;
    add_sections(g, i, 1);
    g->renderingLoopIndex = 0;
    keep_last_points(g, previous);

    for (i = 0; i < 2; i++) {
        place_segment(g, 1, previous, i);
        place_walls(g);
        if (g->section_count < LAST_SECTION) add_sections(g, 2, 0);
        keep_last_points(g, previous);
    }

    g->far_section = g->section_count;
    add_far_sections(g);
    if (!NEGATIVE(g->selectedTrackInDivision)) g->opponent_section = -1;
}

/* renderTrackPreviewSegment: one segment on its own, as sections from the lowest up. */
void build_preview_segment(game_state *g, int segment)
{
    int previous[2], last;

    g->currentSegmentIndex = segment;
    g->visibilityAccumulator = 0;
    g->segmentDepthCounter = 0;
    g->renderingLoopIndex = 0;
    g->line_end = 0;
    g->section_count = FIRST_PREVIEW_SECTION;
    previous[0] = previous[1] = -1;
    g->scene.is_preview = 1;
    place_segment(g, 0, previous, 0);
    last = g->maxSegmentIndex;
    g->segmentProcessedFlags[0] = g->segmentProcessedFlags[last * 2] = 0;
    add_sections(g, 0, 1);
    g->scene.is_preview = 0;
    g->far_section = g->section_count;
    g->opponent_section = -1;

    /* Which side to draw first: the left, unless some cross-section is seen from behind. */
    g->renderingOrderMode = 0xe0;
    g->offsetFromRoadCenter = -0x8000;
    if (VIEW_Y[0] > VIEW_Y[1] || VIEW_Y[8] > VIEW_Y[9] || VIEW_Y[last] > VIEW_Y[last + 1]) g->offsetFromRoadCenter = 0;
}

/* ---- The opponent's car ---- */

#define OPPONENT_POINT 122              /* one for each opponentCorner */
#define BOX    128                      /* quadVertexX4 */
#define BODY   132                      /* lbW00D9B8, the lower part */
#define ROOF   136                      /* quadVertexX0 */
#define SHADOW 140                      /* lbW00D9C8 */

static int limited_half(int from, int to)
{
    int v;

    v = W(to - from) >> 1;
    return v > 0xff ? 0xff : v < -0xff ? -0xff : v;
}

/* calculateCoordinateDeltas */
static void measure_axle(game_state *g, int point)
{
    g->scene.xo = W(VIEW_X[point] + (W(VIEW_X[point + 2] - VIEW_X[point]) >> 1));
    g->scene.yo = W(VIEW_Y[point] + (W(VIEW_Y[point + 2] - VIEW_Y[point]) >> 1));
    g->scene.across_x = limited_half(VIEW_X[point], VIEW_X[point + 2]);
    g->scene.across_y = limited_half(VIEW_Y[point], VIEW_Y[point + 2]);
    g->scene.up_x = g->scene.across_y >> 1;
    g->scene.up_y = -g->scene.across_x >> 1;
}

static void car_point(game_state *g, int point, int x, int y)
{
    VIEW_X[point] = W(g->scene.xo + x);
    VIEW_Y[point] = W(g->scene.yo + y);
}

/* The original puts these a pixel further out, so that the sides meet. */
static void widen_box(game_state *g, int point)
{
    VIEW_X[point + 2]++;
    VIEW_X[point + 3]++;
    VIEW_Y[point]++;
    VIEW_Y[point + 3]++;
}

static uint32_t *four_lines(game_state *g, uint32_t *line, int point)
{
    int i;

    for (i = 0; i < 4; i++) *line++ = draw_line(g, point + i, point + ((i + 1) & 3), 0);
    return line;
}

/* setupQuadVerticesWithOffset: a box half as wide as the axle, for a wheel. */
static uint32_t *add_wheel(game_state *g, uint32_t *line, int x, int y)
{
    car_point(g, BOX, x - g->scene.up_x, y - g->scene.up_y);
    car_point(g, BOX + 1, x, y);
    car_point(g, BOX + 2, x + g->scene.across_x / 2, y + g->scene.across_y / 2);
    car_point(g, BOX + 3, x - g->scene.up_x + g->scene.across_x / 2, y - g->scene.up_y + g->scene.across_y / 2);
    widen_box(g, BOX);
    return four_lines(g, line, BOX);
}

static void add_wheels(game_state *g, uint32_t *line)
{
    line = add_wheel(g, line, -g->scene.across_x, -g->scene.across_y);
    add_wheel(g, line, g->scene.across_x - g->scene.across_x / 2, g->scene.across_y - g->scene.across_y / 2);
}

/* clampAndSetupCoordinates: the lines of the opponent's car and its shadow. */
void build_opponent(game_state *g)
{
    static const uint8_t place[4] = { 5, 8, 7, 10 }, order[4] = { 0, 2, 1, 3 };
    int                  shadow[4], i, k, point, slope, x, y;

    slope = W(g->opponentGround[1] - g->opponentGround[0]) >> 1;
    shadow[0] = g->opponentGround[0];
    shadow[1] = W(g->opponentGround[2] - slope);
    shadow[2] = g->opponentGround[1];
    shadow[3] = W(g->opponentGround[2] + slope);
    for (i = 0; i < 4; i++) {
        k = order[i];
        point = OPPONENT_POINT + k;
        shadow[k] = W(shadow[k] + 0x50);
        if (g->opponentCorner[k] < shadow[k]) shadow[k] = g->opponentCorner[k];
        place_x(g, point, g->trackCoordinatesX[place[k]], g->trackCoordinatesY[place[k]]);
        place_y(g, point, W(g->cameraHeightBaseline - g->opponentCorner[k]) >> 2);
        VIEW_X[SHADOW + k] = VIEW_X[point];
        place_y(g, SHADOW + k, W(g->cameraHeightBaseline - shadow[k]) >> 2);
        if (g->opponentCorner[k] >= 0) roll_point(g, point);
        if (shadow[k] >= 0) roll_point(g, SHADOW + k);
    }

    measure_axle(g, OPPONENT_POINT);       /* the end nearer the camera */
    add_wheels(g, g->opponent_lines + 16);
    x = g->scene.across_x / 2;
    y = g->scene.across_y / 2;
    car_point(g, BODY, -x - g->scene.up_x / 2, -y - g->scene.up_y / 2);
    car_point(g, BODY + 3, x - g->scene.up_x / 2, y - g->scene.up_y / 2);
    x = g->scene.across_x / 4 + g->scene.across_x / 8;
    y = g->scene.across_y / 4 + g->scene.across_y / 8;
    car_point(g, BODY + 1, g->scene.up_x - x, g->scene.up_y - y);
    car_point(g, BODY + 2, g->scene.up_x + x, g->scene.up_y + y);
    widen_box(g, BODY);
    four_lines(g, g->opponent_lines + 4, BODY);
    for (i = SHADOW; i < SHADOW + 4; i += 2) {
        VIEW_X[i] = W(VIEW_X[i] - g->scene.up_x);
        VIEW_Y[i] = W(VIEW_Y[i] - g->scene.up_y + 1);
    }

    measure_axle(g, OPPONENT_POINT + 1);
    x = g->scene.across_x / 2;
    y = g->scene.across_y / 2;
    car_point(g, ROOF, -x - g->scene.up_x / 2, -y - g->scene.up_y / 2);
    car_point(g, ROOF + 1, -x, -y);
    car_point(g, ROOF + 2, x, y);
    car_point(g, ROOF + 3, x - g->scene.up_x / 2, y - g->scene.up_y / 2);
    widen_box(g, ROOF);
    four_lines(g, g->opponent_lines + 8, ROOF);
    g->opponent_lines[12] = draw_line(g, BODY, ROOF, 0);
    g->opponent_lines[13] = draw_line(g, BODY + 3, ROOF + 3, 0);
    g->opponent_lines[14] = draw_line(g, BODY + 1, ROOF + 1, 0);
    g->opponent_lines[15] = draw_line(g, BODY + 2, ROOF + 2, 0);
    add_wheels(g, g->opponent_lines + 24);
    for (i = SHADOW + 1; i < SHADOW + 4; i += 2) {
        VIEW_X[i] = W(VIEW_X[i] - g->scene.up_x);
        VIEW_Y[i] = W(VIEW_Y[i] - g->scene.up_y);
    }
    g->opponent_lines[32] = draw_line(g, SHADOW, SHADOW + 2, 0);
    g->opponent_lines[33] = draw_line(g, SHADOW, SHADOW + 1, 0);
    g->opponent_lines[34] = draw_line(g, SHADOW + 1, SHADOW + 3, 0);
    g->opponent_lines[35] = draw_line(g, SHADOW + 2, SHADOW + 3, 0);
}
