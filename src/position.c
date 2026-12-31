/*
 * Where the player's car is on the track. Comments give the original names
 * where they differ.
 *
 * The map is 16 by 16 squares of $800 units. A road position is a distance
 * across the road (lateral) and along the segment (forward); the road is $180
 * wide, so its centre is at $C0.
 */
#include "physics.h"
#include "position.h"
#include "state.h"
#include "track.h"

#define CURVE_ADJUSTMENTS 0x4dfb8       /* lbL04DFB8 */

#define SQUARE     0x800
#define MAP_SIZE   0x08000000u          /* in the units of cameraWorld */
#define ROAD_HALF  0xc0
#define GROUND     0x1000
#define REAR       2

/* calculateCameraTransform and convertCameraToGridSpace */
void calculate_camera_transform(game_state *g)
{
    int      v;
    uint32_t x, z;

    g->cameraRotationFlags = HIGH(g->cameraAngle[Y] + 0x2000) & 0xc0;

    /* A position exactly on a boundary would belong to two squares. */
    if (!(g->cameraWorld[X] & 0xffff)) g->cameraWorld[X]++;
    if (!(g->cameraWorld[Z] & 0xffff)) g->cameraWorld[Z]++;
    v = g->cameraWorld[X] >> 15;
    g->subGridOffsetX = LOW(v);
    g->trackViewOffsetX = HIGH(v);
    v = g->cameraWorld[Z] >> 15;
    g->subGridOffsetZ = LOW(v);
    g->trackViewOffsetY = HIGH(v);

    g->carHeightPosition = W(g->cameraWorld[Y] >> 11);
    v = g->averageWheelVelocity;
    v = (v & 0xffff) >= 0x500 ? v * 2 + 0x280 : v + 0x780;
    if (g->cameraAngle[X] < 0) v -= g->cameraAngle[X] >> 1;
    g->cameraHeightBaseline = W((W(v) >> 4) + g->carHeightPosition);

    /* Turn the map so that the view is along +z, give or take 45 degrees. */
    switch (g->cameraRotationFlags) {
    case 0x00:
        x = g->cameraWorld[X];
        z = g->cameraWorld[Z];
        break;
    case 0x40:
        x = MAP_SIZE - g->cameraWorld[Z];
        z = g->cameraWorld[X];
        break;
    case 0x80:
        x = MAP_SIZE - g->cameraWorld[X];
        z = MAP_SIZE - g->cameraWorld[Z];
        break;
    default:
        x = g->cameraWorld[Z];
        z = MAP_SIZE - g->cameraWorld[X];
        break;
    }
    v = -(int) (x >> 12 & (SQUARE - 1));
    g->cameraGridOffsetXHigh = HIGH(v);
    g->baseCoordinateX = (g->baseCoordinateX & ~0xff) | LOW(v);
    v = -(int) (z >> 12 & (SQUARE - 1));
    g->cameraGridOffsetZHigh = HIGH(v);
    g->baseCoordinateY = (g->baseCoordinateY & ~0xff) | LOW(v);
    g->cameraYawPerspectiveOffset = ((g->cameraAngle[Y] + 0x2000) & 0x3ffe) - 0x2000;
}

/* transformSegmentToViewSpace: the segment's corner relative to the car. */
void transform_segment(game_state *g, int segment)
{
    int x, z, swap;

    x = (g->trackSegmentCoordinates[segment] & 0x0f) - g->trackViewOffsetX;
    z = (g->trackSegmentCoordinates[segment] >> 4) - g->trackViewOffsetY;
    if (g->cameraRotationFlags & 0x40) {
        swap = x;
        x = z;
        z = swap;
    }
    if (g->cameraRotationFlags == 0x40 || g->cameraRotationFlags == 0x80) x = -x;
    if (g->cameraRotationFlags & 0x80) z = -z;
    g->square_x = (int8_t) x;
    g->square_z = (int8_t) z;
    g->baseCoordinateX = W((x * 8 + g->cameraGridOffsetXHigh) * 256 | LOW(g->baseCoordinateX));
    g->baseCoordinateY = W((z * 8 + g->cameraGridOffsetZHigh) * 256 | LOW(g->baseCoordinateY));
}

/*
 * applyTrackDirectionTransform, and with the centre of a curve,
 * interpolateOpponentTrackPositionFromData: turn to the segment's direction.
 */
static void direction_transform(game_state *g, int *across, int *along)
{
    int x, y;

    x = g->baseCoordinateX;
    y = g->baseCoordinateY;
    switch (g->trackHeightDifference) {
    case 0x00:
        *across = W(-x);
        *along = W(-y);
        break;
    case 0x40:
        *across = W(-y);
        *along = W(SQUARE + x);
        break;
    case 0x80:
        *across = W(SQUARE + x);
        *along = W(SQUARE + y);
        break;
    default:
        *across = W(SQUARE + y);
        *along = W(-x);
        break;
    }
}

void centre_transform(game_state *g, int a, int b, int *x, int *y)
{
    switch (g->trackHeightDifference) {
    case 0x00:
        *x = W(g->baseCoordinateX + a);
        *y = W(g->baseCoordinateY + b);
        break;
    case 0x40:
        *x = W(g->baseCoordinateX - b + SQUARE);
        *y = W(g->baseCoordinateY + a);
        break;
    case 0x80:
        *x = W(g->baseCoordinateX - a + SQUARE);
        *y = W(g->baseCoordinateY - b + SQUARE);
        break;
    default:
        *x = W(g->baseCoordinateX + b);
        *y = W(g->baseCoordinateY - a + SQUARE);
        break;
    }
}

/* calculatePerspectiveAdjustment: correct the error in magnitude(). */
static int adjust_radius(game_state *g, int x, int y, int radius)
{
    uint32_t error;

    error = (uint32_t) (x * x) + (uint32_t) (y * y) - (uint32_t) (radius * radius);
    return W(radius + (scale(W(error >> 8), game_data[CURVE_ADJUSTMENTS + g->trackGeometryTypeIndex] << 7) >> 4));
}

/*
 * applyTrackSegmentGeometry: the car's road position on the current segment.
 * Near the end of some curves it moves on to the next segment.
 */
static void apply_segment_geometry(game_state *g)
{
    const uint8_t *p;
    polar          direction;
    int            x, y, slope, angle, radius, along, shift, saved;

    for (;;) {
        load_segment_configuration(g, g->currentSegmentIndex);
        p = geometry(g->geometryDatabaseOffset);
        transform_segment(g, g->currentSegmentIndex);
        g->trackHeightDifference = LOW(g->cameraRotationFlags - g->segmentSlopeFlags);
        slope = g->segmentSlopeFlags << 8;

        if (!NEGATIVE(g->segmentSteeringFlags)) {
            direction_transform(g, &x, &y);
            if (g->segmentSteeringFlags & 0x40) {        /* diagonal */
                g->lateralRoadPosition = W(scale(W(x - y), 0xb5 << 7) - word_at(p + 2));
                g->forwardRoadPosition = scale(W(x + y), p[7] << 7);
                g->segmentTargetAngle = W(word_at(p + 4) + slope);
            } else {
                g->lateralRoadPosition = W(x - word_at(p + 2));
                g->forwardRoadPosition = y;
                g->segmentTargetAngle = W(slope);
            }
            return;
        }

        centre_transform(g, word_at(p + 2), word_at(p + 4), &x, &y);
        direction = angle_of(x, y);
        radius = magnitude(x, y, direction.ratio);
        angle = direction.angle + (g->cameraRotationFlags << 8) + 0x8000;
        g->segmentTargetAngle = W(angle + 0x4000 - (g->trackDirectionInversionFlag << 8));

        along = scale(absolute(W(angle - word_at(p + 6) * 64 - slope)), p[8] << 7);
        shift = 1 - (g->segmentSteeringFlags & 3);
        along = shift < 0 ? along << -shift : (along & 0xffff) >> shift;
        g->forwardRoadPosition = W(along);
        if ((int8_t) (((along & 0xffff) >> 7) + 2) < (int8_t) g->trackSegmentLimit) break;
        if (g->trackGeometryTypeIndex != 1 && g->trackGeometryTypeIndex != 3) break;
        saved = g->currentSegmentIndex;
        if (g->reverseDirectionFlag) retreat_segment(g);
        else advance_segment(g);
        if ((g->trackSegmentPropertiesTable[g->currentSegmentIndex] & 0x0f) != 4) {
            g->currentSegmentIndex = saved;
            break;
        }
    }
    g->lateralRoadPosition = W(word_at(p + 9) - adjust_radius(g, x, y, radius));
    if (g->trackDirectionInversionFlag) g->lateralRoadPosition = W(-g->lateralRoadPosition);
}

static void check_road_boundaries(game_state *g)
{
    int offset, distance, i;

    offset = W(g->lateralRoadPosition - ROAD_HALF);
    if (g->reverseDirectionFlag) offset = W(-offset);
    g->offsetFromRoadCenter = offset;
    distance = absolute(offset);
    g->offRoadSideFlags = distance < ROAD_HALF ? 0 : offset < 0 ? 0x80 : 0x02;

    if (distance >= 0x100) {
        if (NEGATIVE(g->offTrackStateFlags)) return;
        g->offTrackStateFlags = 0x80;
        g->trackSideIndicator = HIGH(offset);
        g->restartTimerCountdown = 0x10 * FRAMERATE_MULTIPLIER;
        for (i = 0; i < 32; i++) g->debrisParticleYPositions[i] = 0xd4;
    } else if (!(g->offTrackStateFlags & 0x40)) {
        g->offTrackStateFlags = 0;
        g->raceCompletionCheckFlag = 0;
    }
}

/*
 * getSegmentAtGridCoordinate and findSegmentBySubGridAdjustment: the segment
 * on the car's square, or on the square beyond its nearest edge. Returns $FF
 * if there is none.
 */
static int find_segment(game_state *g)
{
    int square, segment, x, z;

    if (g->trackViewOffsetX >= 16 || g->trackViewOffsetY >= 16) return 0xff;
    square = g->trackViewOffsetY << 4 | g->trackViewOffsetX;
    segment = g->trackSegmentGrid[square];
    if (segment != 0xff) return segment;

    x = g->subGridOffsetX;
    z = g->subGridOffsetZ;
    if (z < x && x + z >= 0x100) {
        if (g->trackViewOffsetX == 15) return 0xff;
        square++;
    } else if (z < x) {
        if (g->trackViewOffsetY == 0) return 0xff;
        square -= 0x10;
    } else if (x + z >= 0x100) {
        if (g->trackViewOffsetY == 15) return 0xff;
        square += 0x10;
    } else {
        if (g->trackViewOffsetX == 0) return 0xff;
        square--;
    }
    return g->trackSegmentGrid[square];
}

/* calculateTrackPosition: progress in the direction of the race. */
static void calculate_track_position(game_state *g)
{
    int length, v;

    length = W(g->trackModeParameter << 8);
    v = g->forwardRoadPosition;
    if (g->reverseDirectionFlag) v = W(length - v);
    g->trackProgressionByte = v;
    v = W(v + 0x40);
    g->trackProgressionOffset = v;
    if (v >= length) {
        g->trackProgressionOffset = W(0x8000 | LOW(v));
        v = 0;
    }
    g->renderingLoopIndex = LOW((HIGH(v) + 1) * 4);
    v = 0x20 - HIGH(g->trackProgressionByte);
    if (g->trackProgressionOffset < 0) v += g->trackModeParameter;
    g->segmentDepthCounter = g->visibilityAccumulator = LOW(v);
}

/*
 * The part of processGameFrame that finds the player's car on the track.
 * Returns 0 if the car is off the map.
 */
int locate_player(game_state *g)
{
    int segment;

    segment = find_segment(g);
    if (segment == 0xff) {
        g->offTrackStateFlags = 0xc0;
        g->trackProgressionOffset = W(g->prevTrackProgressionOffset << 8 | LOW(g->trackProgressionOffset));
        g->visibilityAccumulator = g->prevVisibilityAccumulator;
        g->segmentDepthCounter = g->prevSegmentDepthCounter;
        return 0;
    }
    g->currentSegmentIndex = segment;
    apply_segment_geometry(g);
    check_road_boundaries(g);
    g->playerSegmentIndex = g->currentSegmentIndex;
    if (!(g->offTrackStateFlags & 0x40)) g->lastValidSegmentIndex = g->currentSegmentIndex;
    calculate_track_position(g);
    g->prevTrackProgressionOffset = HIGH(g->trackProgressionOffset);
    g->prevVisibilityAccumulator = g->visibilityAccumulator;
    g->prevSegmentDepthCounter = g->segmentDepthCounter;
    return 1;
}

static int can_start_on(game_state *g, int segment)
{
    int i;

    if (NEGATIVE(game_data[GEOMETRY_TYPES + (g->trackSegmentPropertiesTable[segment] & 0x0f)])) return 0;
    for (i = 0; i < g->trackFeatureCount; i++)
        if (g->trackFeatureData[i] == segment) return 0;
    return 1;
}

/* applyCameraLateralOffset: start to one side of the road. */
static void offset_sideways(game_state *g)
{
    int side;

    side = NEGATIVE(g->trackSideIndicator) ? -(0xa0 << 7) : 0xa0 << 7;
    g->cameraWorld[Z] += scale(W(-g->matrix[2]), side) * 64;
    g->cameraWorld[X] += scale(g->matrix[3], side) * 64;
}

/* The range from rotatedCameraX up to opponentFrontWheelAccel. */
static void clear_car(game_state *g)
{
    int i;

#define CLEAR(kind, name, offset, count) \
    if (offset >= 0x0d5cc && offset < 0x0d65e) \
        for (i = 0; i < count; i++) ((int *) &g->name)[i] = 0;
    STATE(CLEAR)
}

/* initializePlayerAtSegment: put the car above the road, ready to be lowered. */
void place_player(game_state *g, int segment)
{
    int square, turn, i;

    g->currentSegmentIndex = segment;
    while (!can_start_on(g, g->currentSegmentIndex)) retreat_segment(g);
    g->playerSegmentIndex = g->currentSegmentIndex;
    clear_car(g);
    g->raceStartTimer = 0xf0;
    load_segment_configuration(g, g->currentSegmentIndex);
    square = g->trackSegmentCoordinates[g->currentSegmentIndex];
    g->cameraWorld[X] = ((square & 0x0f) * 0x80 + 0x40) << 16;
    g->cameraWorld[Z] = ((square >> 4) * 0x80 + 0x40) << 16;
    g->cameraWorld[Y] = 0x04000000;
    turn = g->trackGeometryTypeIndex == 4 || g->trackGeometryTypeIndex == 10 ? 0x20 : 0;
    g->cameraAngle[Y] = W(((g->segmentSlopeFlags ^ g->reverseDirectionFlag) + turn) << 8);

    calculate_camera_transform(g);
    apply_segment_geometry(g);
    check_road_boundaries(g);
    update_game_physics(g);

    g->cameraWorld[Y] = 0x00100000;
    if (g->raceStartComplete) {
        g->cameraWorld[Y] = g->wheelHeight[REAR] * 512 + 0x00180000;
        g->raceStartTimer = 0xe6;
    }
    g->trackSurfaceHeight = W(g->wheelHeight[REAR] >> 2);
    offset_sideways(g);
    for (i = 0; i < 3; i++) {
        g->wheelHeight[i] = g->trackSurface[i] = GROUND;
        g->previousSuspension[i] = 0;
    }
    calculate_camera_transform(g);
    g->chainVerticalPosition = 0xb0;
    g->chainLiftVelocity = 8 / FRAMERATE_MULTIPLIER;
}
