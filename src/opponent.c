/*
 * The opponent's car: how it drives, its springs, its place on the track and
 * collisions with the player. Comments name the original routines.
 *
 * Its wheels are in the order front left, front right, rear, as the player's.
 * The two-computer game is left out.
 */
#include "opponent.h"
#include "physics.h"
#include "position.h"
#include "state.h"
#include "track.h"

/* Offsets in the game data. */
#define TRAITS            0x1068a       /* opponentBehaviorTraits */
#define DISTANCE_LOOKUP   0x1084a       /* distanceLookupTable: half of the car's width when it leans */
#define MOVEMENT_PATTERNS 0x4d734       /* aiMovementPatterns */
#define DAMPING           0x55bea       /* opponentSuspensionDampingTable */

/* opponentBehaviorTraits */
#define FOLLOWS    0x02
#define HOPS       0x04
#define AGGRESSIVE 0x08
#define BLOCKS     0x20

#define LEFT_SIDE  0x20                 /* places to aim for on the road */
#define RIGHT_SIDE 0xe0
#define LOWEST     (-0x60)

enum { FRONT_LEFT, FRONT_RIGHT, REAR };

static int has_trait(game_state *g, int trait)
{
    return game_data[TRAITS + g->opponentID] & trait;
}

/* ---- Springs ---- */

/* averageWheelVelocities */
static void share_velocity(game_state *g, int a, int b)
{
    g->opponentWheelVelocity[a] = g->opponentWheelVelocity[b]
        = W(g->opponentWheelVelocity[a] + g->opponentWheelVelocity[b]) >> 1;
}

/*
 * updateOpponentWheelSuspension: keep two wheels within a height of each other.
 * Returns the difference in height before that.
 */
static int limit_lean(game_state *g, int limit, int a, int b)
{
    const uint8_t *p;
    int            difference, excess, i;

    difference = W(g->opponentWheelPosition[a] - g->opponentWheelPosition[b]);
    excess = W(limit - absolute(difference));
    if (excess < 0) {
        i = difference < 0 ? b : a;
        g->opponentWheelPosition[i] = W(g->opponentWheelPosition[i] + excess);
        share_velocity(g, FRONT_LEFT, FRONT_RIGHT);
        if (b != REAR) return difference;
        share_velocity(g, REAR, FRONT_RIGHT);
        share_velocity(g, FRONT_LEFT, FRONT_RIGHT);
    }
    if (b != REAR || g->aiEnabled) return difference;
    if (W(g->opponentWheelVelocity[a] - g->opponentWheelVelocity[REAR]) >= 0x10) return difference;
    p = game_data + DAMPING;
    for (i = 0; i < 3; i++)
        g->opponentWheelVelocity[i] = W(g->opponentWheelVelocity[i] + (p[i * 2] << 8 | p[i * 2 + 1]));
    return difference;
}

/* convertOpponentWheelsToCarFootprint: the rear has one spring but two corners. */
static void find_corners(game_state *g)
{
    int left, right, rear, half;

    left = W(g->opponentWheelPosition[FRONT_LEFT] + 0x50);
    right = W(g->opponentWheelPosition[FRONT_RIGHT] + 0x50);
    rear = W(g->opponentWheelPosition[REAR] + 0x50);
    half = W(right - left) >> 1;
    g->opponentCorner[0] = left;
    g->opponentCorner[1] = W(rear - half);
    g->opponentCorner[2] = right;
    g->opponentCorner[3] = W(rear + half);
}

/* calculateOpponentWheelForces */
static void update_springs(game_state *g)
{
    int clearance, height, v, touching, sum, i;

    clearance = NEGATIVE(g->segmentSteeringFlags) ? 0x7c : 0x28;
    g->minBoundaryDistance = -0x8000;
    touching = sum = 0;
    for (i = 0; i < 3; i++) {
        height = W(g->opponentGround[i] - g->opponentWheelPosition[i]);
        if (height >= g->minBoundaryDistance) g->minBoundaryDistance = height;
        height = W(height + clearance);
        if (height < LOWEST) height = LOWEST;
        v = W(height - g->opponentWheelHeight[i]);
        v = W((v * (0x114 * FRAMERATE_MULTIPLIER) >> 8) + height);
        if (v < 0) v = 0;
        if (v > 0x3ff) v = 0x3ff;
        touching |= v;
        g->opponentWheelAcceleration[i] = v - clearance;
        g->opponentWheelHeight[i] = height;
        sum += v - clearance;
    }
    g->aiEnabled = LOW(touching >> 8 | touching);
    for (i = 0; i < 3; i++) g->opponentWheelForce[i] = (sum + g->opponentWheelAcceleration[i] * 5) >> 3;

    if (has_trait(g, HOPS) && !((g->opponentWheelVelocity[REAR] | g->opponentWheelForce[REAR]) & 0xfffc)
        && !(next_random(&g->random) & 0x0f))
        g->opponentWheelVelocity[REAR] = 0xa0;

    for (i = 0; i < 3; i++) {
        g->opponentWheelVelocity[i] = W(g->opponentWheelVelocity[i] + per_step(g->opponentWheelForce[i]));
        g->opponentWheelPosition[i] = W(g->opponentWheelPosition[i] + (per_step(g->opponentWheelVelocity[i]) >> 1));
    }
    v = limit_lean(g, 0x128, FRONT_LEFT, FRONT_RIGHT);
    limit_lean(g, 0x170, v < 0 ? FRONT_RIGHT : FRONT_LEFT, REAR);
    find_corners(g);
}

/* ---- Driving ---- */

/* processOpponentAI: swerve now and then when the player is just ahead. */
static void plan_movement(game_state *g)
{
    const int8_t *pattern;
    int           timer, i;

    if (!g->aiEnabled) return;
    pattern = (const int8_t *) game_data + MOVEMENT_PATTERNS;
    g->opponentSegmentOffset1 = g->opponentSegmentOffset2 = g->aiMovementOverride = 0;
    timer = g->aiActionTimer;
    if (timer) {
        if (!NEGATIVE(g->frameThrottleFlag)) g->aiActionTimer--;
        i = (timer + g->aiPatternOffset) & 15;
        if (pattern[i] >= 0) g->opponentSegmentOffset1 = pattern[i];
        else g->opponentSegmentOffset2 = LOW(-pattern[i]);
        g->aiMovementOverride = LOW(pattern[(i + 5) & 15]);
    } else if (!NEGATIVE(g->segmentVisibilityData[g->opponentSegmentIndex])
               && !NEGATIVE(g->opponentAheadFlag) && !NEGATIVE(g->segmentSteeringFlags)
               && NEGATIVE(g->aiPatternControlFlags)) {
        g->aiPatternOffset = g->aiPatternControlFlags & 0x40 ? 0x10 : 0x08;
        if (g->opponentID >= (next_random(&g->random) & 0x1f)) g->aiActionTimer = 0x10;
    }
    g->aiPatternControlFlags = g->reverseDirectionFlag >> 1 ^ g->segmentSteeringFlags;
}

/* setAITargetSpeed. The target is an acceleration by the time it is used. */
static void set_target_speed(game_state *g)
{
    int high;

    high = LOW(g->aiBaseSpeedHigh - (g->aiActionTimer ? 0x19 : 0));
    g->aiTargetSpeed = g->aiEnabled ? W(g->aiBaseSpeedLow << 8 | high) : 0;
}

/* applyOpponentCollisionAvoidance: keep to the segment's speed limit. */
static void obey_limit(game_state *g)
{
    int limit, excess;

    if (!g->aiEnabled) return;
    limit = g->segmentVisibilityData[g->opponentSegmentIndex];
    if (!NEGATIVE(limit) && limit >= g->aiLookAheadDistance) limit = g->aiLookAheadDistance;
    excess = HIGH(g->aiCurrentSpeed) - (limit & 0x7f);
    if (excess >= 0) g->boundaryCollisionDirectionFlag = 0x80;
    if (excess == 0) return;
    if (excess > 0) {
        g->aiTargetSpeed = W(-g->aiTargetSpeed);
        if (excess < 0x0e) return;
    }
    excess = LOW(excess);
    if (!NEGATIVE(g->segmentVisibilityData[g->opponentSegmentIndex]) && NEGATIVE(excess)
        && g->boundaryCollisionDirectionFlag) {
        if (excess >= 0xfe) return;
        g->boundaryCollisionDirectionFlag &= 0x7f;
    }
    g->aiTargetSpeed = W(g->aiTargetSpeed * 2);
}

/* updateOpponentAcceleration */
static void accelerate(game_state *g)
{
    int drag, speed, slope, v;

    drag = 0;
    speed = HIGH(g->aiCurrentSpeed);
    if (!NEGATIVE(speed)) {
        v = LOW(g->aiCurrentSpeed >> 7);
        if (NEGATIVE(g->draftingTimer) && NEGATIVE(g->opponentAheadFlag)) v = v < 0x14 ? 0 : v - 0x14;
        drag = v * speed >> 6;
        if (g->aiEnabled && g->aiTargetSpeed >= 0) {
            v = g->aiTargetSpeed - speed;
            if (NEGATIVE(g->segmentSteeringFlags)) v -= speed + 0x23;
            g->aiTargetSpeed = W(v);
        }
    }
    v = g->aiTargetSpeed - drag;
    if (g->aiEnabled) {
        slope = W((((g->opponentGround[FRONT_LEFT] + g->opponentGround[FRONT_RIGHT]) & 0xffff) >> 1)
                  - g->opponentGround[REAR]);
        drag = (slope < 0 ? -slope : slope);
        if (drag >= 0x200) drag = 0x1fe;
        drag >>= 1;
        drag += drag >> 2;
        v += slope < 0 ? -drag : drag;
    }
    g->aiCurrentSpeed = W(g->aiCurrentSpeed + per_step(W(v)));
    if (g->aiCurrentSpeed < 0) g->aiCurrentSpeed = 0;
}

/* processOpponentLogic */
static void drive(game_state *g)
{
    int v;

    if (!g->raceStartComplete || g->crashRecoveryTimer) return;
    load_segment_configuration(g, g->opponentSegmentIndex);
    update_springs(g);
    plan_movement(g);
    set_target_speed(g);
    obey_limit(g);
    accelerate(g);

    v = W(per_step(scale(g->aiCurrentSpeed, g->segmentOrientationAlternate << 7))) * 8 + g->opponentSpeedFractional;
    g->opponentSpeedFractional = LOW(v);
    v = W(g->opponentSubSegmentProgress + (v >> 8));
    if (HIGH(v) >= g->trackModeParameter) {
        v = W(v - (g->trackModeParameter << 8));
        if (++g->opponentSegmentIndex >= g->numTrackSegments) g->opponentSegmentIndex = 0;
    }
    g->opponentSubSegmentProgress = v;
}

/* ---- Beside the player ---- */

/* calculatePlayerDistance: the shorter way round the track */
static void measure_distance(game_state *g)
{
    int v, distance;

    v = W(W(g->opponentSubSegmentProgress - g->trackProgressionByte) >> 3);
    v = W(v + g->segmentWorldPositions[g->opponentSegmentIndex] - g->segmentWorldPositions[g->playerSegmentIndex]);
    g->playerDistanceDifference = v;
    distance = absolute(v) & 0xffff;
    v = (g->startWorldPosition - distance) & 0xffff;
    if (v >= distance) v = distance;
    g->opponentDistance = v;
    v = g->playerDistanceDifference ^ (v == distance ? 0 : 0x8000);
    g->opponentAheadFlag = HIGH(v);
}

/*
 * calculateOpponentCollisionForces. across is the distance between the cars
 * across the road; player_right: the player is on the right.
 */
static void collide(game_state *g, int across, int player_right)
{
    int height, v, i;

    if (!g->raceStartComplete) return;
    if (!g->aiEnabled || !g->wheelMovementActive) {
        height = W(g->carHeightPosition - g->opponentWheelPosition[FRONT_LEFT]);
        v = absolute(W(height + 0x28));
        if (v >= 0xc0) {
            g->opponentCollisionTimer = 3 * FRAMERATE_MULTIPLIER;
            return;
        }
        if (g->opponentCollisionTimer) {
            g->opponentCollisionTimer--;
            v = 0x100 - v;
            g->verticalOpponentCollisionForce = W((height < 0 ? -v : v) * 16);
        }
    }
    if (across < 0x2d && LOW(g->opponentDistance) < 8)
        g->lateralOpponentCollisionForce = W((player_right ? 0x0800 : 0xf800) | LOW(g->lateralOpponentCollisionForce));
    if (!NEGATIVE(g->opponentCollisionActive)) {
        v = W((g->crashRecoveryTimer ? 0 : g->aiCurrentSpeed) - g->carLocalVelocity[Z]);
        g->forwardOpponentCollisionForce = (v >> 1) + (v < 0 ? -3 : 3);
    }
    g->collisionActiveFlag = 0x80;
    g->opponentCollisionActive = 0x80;
    if (NEGATIVE(g->frameThrottleFlag)) return;
    v = 0x200 + absolute(g->lateralOpponentCollisionForce) + absolute(g->verticalOpponentCollisionForce)
      + absolute(g->forwardOpponentCollisionForce);
    for (i = 0; i < 3; i++) {
        g->accumulatedForce[i] += HIGH(v);
        if (g->accumulatedForce[i] > 0xff) g->accumulatedForce[i] = 0xff;
    }
    g->damageAccumulationActive = 0x80;
}

/* adjustOpponentPositionStandard: pass on the side with more room. */
static void pass_player(game_state *g, int across, int player_right)
{
    if (across >= 0x38) return;
    if (player_right) g->opponentTargetLateralPosition = g->playerLateralPosition < 0x60 ? RIGHT_SIDE : LEFT_SIDE;
    else g->opponentTargetLateralPosition = g->playerLateralPosition >= 0xa0 ? LEFT_SIDE : RIGHT_SIDE;
}

/* The part of handleOpponentPositioning that chooses where to aim. */
static void choose_position(game_state *g)
{
    int across, player_right, distance, ahead, i;

    g->draftingTimer = 0;
    g->opponentTargetLateralPosition = g->opponentLateralPosition;
    across = g->opponentLateralPosition - g->playerLateralPosition;
    player_right = across < 0;
    if (player_right) across = -across;
    distance = g->opponentDistance;
    ahead = NEGATIVE(g->opponentAheadFlag);

    if (distance < 0x100) {
        if (distance < 0x40 && (ahead || across < 0x32)) g->draftingTimer = 0xff;
        if (distance < 0x10 && across < 0x32 && (g->lateralRoadPosition & 0xffff) < 0x180) {
            collide(g, across, player_right);
        } else {
            g->opponentCollisionTimer = 0;
            g->opponentCollisionActive = 0;
        }
        if (distance < 0x18) {
            if (!has_trait(g, AGGRESSIVE) || ahead || distance < 0x0e) {
                if (across < 0x38) g->opponentTargetLateralPosition = player_right ? LEFT_SIDE : RIGHT_SIDE;
                return;
            }
            distance = 0x100;
        } else if (ahead) {
            pass_player(g, across, player_right);
            return;
        } else if (distance < 0x32) {
            if (has_trait(g, FOLLOWS)) g->opponentTargetLateralPosition = g->playerLateralPosition;
            else pass_player(g, across, player_right);
        } else if (distance < 0xc8 && has_trait(g, BLOCKS)) {
            pass_player(g, across, player_right);
        } else {
            distance = 0x100;
        }
    }
    if (distance >= 0x100) {
        i = has_trait(g, AGGRESSIVE) ? 0x6e : 0x40;
        g->opponentTargetLateralPosition = g->opponentID & 1 ? LOW(~i) : i;
    }

    /* Keep to the middle of the road for a bend. */
    g->currentSegmentIndex = g->opponentSegmentIndex;
    for (i = 0; i < 2; i++) {
        if (NEGATIVE(game_data[GEOMETRY_TYPES + (g->trackSegmentPropertiesTable[g->currentSegmentIndex] & 0x0f)]))
            g->opponentTargetLateralPosition = 0x80;
        advance_segment(g);
    }
}

/* The rest of handleOpponentPositioning. */
static void steer(game_state *g)
{
    int v, right;

    v = g->aiMovementOverride;
    right = !NEGATIVE(v);
    if (!v) {
        v = g->opponentTargetLateralPosition - g->opponentLateralPosition;
        right = v > 0;
        v = LOW(v);
    }
    if (right ? v < 0x10 : v >= 0xf0 || v == 0) return;
    v = g->opponentLateralPosition + (right ? 1 : -1);
    if (g->aiEnabled && v >= 0x20 && v < 0xe1) g->opponentLateralPosition = v;
}

/* ---- Place on the track ---- */

/* calculateTrackCoordinateBehindOpponent */
static int find_behind(game_state *g, int distance)
{
    int v;

    g->currentSegmentIndex = g->opponentSegmentIndex;
    v = W(g->opponentSubSegmentProgress - distance);
    if (v < 0) {
        retreat_segment(g);
        load_segment_configuration(g, g->currentSegmentIndex);
        v = W(v + (g->trackModeParameter << 8));
    }
    g->opponentRearDistance = v;
    g->opponentRearSegment = g->currentSegmentIndex;
    return v;
}

/*
 * processTrackCharacteristics: the edges of the road at two distances along
 * the segment, as left and right, then left and right.
 */
void find_road_edges(game_state *g, int distance)
{
    const uint8_t *p;
    int            offset, i, point;

    p = geometry(g->geometryDatabaseOffset);
    if (g->reverseDirectionFlag) distance = g->trackModeParameter - distance - 1;
    offset = distance * 8 + p[0] + 7;
    for (i = 0; i < 4; i++) {
        point = g->reverseDirectionFlag ? 3 - i : i;
        centre_transform(g, word_at(p + LOW(offset)), word_at(p + LOW(offset + 2)),
                         &g->trackCoordinatesX[point], &g->trackCoordinatesY[point]);
        offset += 4;
    }
}

static int between(int from, int to, int fraction, int base)
{
    return W((W(to - from) * fraction >> 8) + base);
}

/*
 * interpolateCoordinatePair: set a point part of the way from point a to
 * point b, or if beyond, the same way on from point b.
 */
void interpolate_point(game_state *g, int to, int a, int b, int fraction, int beyond)
{
    int *x, *y;

    x = g->trackCoordinatesX;
    y = g->trackCoordinatesY;
    x[to] = between(x[a], x[b], fraction, x[beyond ? b : a]);
    y[to] = between(y[a], y[b], fraction, y[beyond ? b : a]);
}

/* calculateAndStoreBounds */
static int ground_at(game_state *g, const int *point, int across)
{
    g->lateralTrackPosition = LOW(across);
    return W(surface_height(g, point) >> 3);
}

static void check_bend(game_state *g, const int *point)
{
    if (absolute(W(point[0] - point[2])) >= 0x14) g->curveSmoothingFlag = 0x80;
}

/*
 * setupTrackGeometryForFrame: the ground under the opponent's wheels, and the
 * points on the road that the car is drawn from. Points 0 to 3 are the road's
 * edges, 4 and 6 the edges beside the front of the car, 5 and 7 its front
 * wheels, and 8 and 10 its rear wheels.
 */
static void find_ground(game_state *g)
{
    int *x, *y, point[6], distance, first, along, half, dx, dy, i;

    distance = find_behind(g, 0x40);
    load_segment_configuration(g, g->currentSegmentIndex);
    transform_segment(g, g->currentSegmentIndex);
    g->trackHeightDifference = LOW(g->cameraRotationFlags - g->segmentSlopeFlags);

    first = HIGH(distance) * 2;
    for (i = 0; i < 4; i++) point[i] = track_point(g, first + i);
    if (first + 4 >= g->trackSegmentLimit) {
        advance_segment(g);
        load_segment_configuration(g, g->currentSegmentIndex);
        for (i = 0; i < 2; i++) point[4 + i] = track_point(g, 2 + i);
        retreat_segment(g);
        load_segment_configuration(g, g->currentSegmentIndex);
    } else {
        for (i = 4; i < 6; i++) point[i] = track_point(g, first + i);
    }

    /*
     * The original means to swerve each edge by its own offset, but reads
     * aiActionTimer for the second.
     */
    find_road_edges(g, HIGH(distance));
    along = LOW(distance) + g->opponentSegmentOffset1;
    interpolate_point(g, 4, 0, 2, LOW(along), along > 0xff);
    along = LOW(distance) + g->aiActionTimer;
    interpolate_point(g, 6, 1, 3, LOW(along), along > 0xff);

    along = LOW(distance);
    g->forwardPositionIntermediate = (g->forwardPositionIntermediate & ~0xff) | along;
    half = game_data[DISTANCE_LOOKUP
                     + (absolute(W(g->opponentWheelPosition[0] - g->opponentWheelPosition[1])) >> 4)];
    g->opponentGround[FRONT_LEFT] = ground_at(g, point, g->opponentLateralPosition - half);
    interpolate_point(g, 5, 4, 6, g->opponentLateralPosition - half, 0);
    g->opponentGround[FRONT_RIGHT] = ground_at(g, point, g->opponentLateralPosition + half);
    interpolate_point(g, 7, 4, 6, g->opponentLateralPosition + half, 0);
    check_bend(g, point);

    /* calculateRoadEdgeControlPoints: the rear is square to the front. */
    x = g->trackCoordinatesX;
    y = g->trackCoordinatesY;
    dx = W(x[7] - x[5]);
    dx += dx >> 1;
    dy = W(y[7] - y[5]);
    dy += dy >> 1;
    for (i = 0; i < 2; i++) {
        x[8 + i * 2] = W(x[5 + i * 2] - dy);
        y[8 + i * 2] = W(y[5 + i * 2] + dx);
    }
    along += 0x80;
    g->forwardPositionIntermediate = (g->forwardPositionIntermediate & ~0xff) | LOW(along);
    first = along > 0xff ? 2 : 0;
    g->opponentGround[REAR] = ground_at(g, point + first, g->opponentLateralPosition);
    check_bend(g, point + first);
    find_behind(g, 0xff);
}

void place_opponent(game_state *g)
{
    int height, i;

    find_ground(g);
    height = (next_random(&g->random) & 0x7f) + 0x68;
    for (i = 0; i < 3; i++) g->opponentWheelPosition[i] = W(g->opponentGround[i] + height);
}

/* The part of processGameFrame that moves the opponent. */
void update_opponent(game_state *g, int on_map)
{
    g->curveSmoothingFlag = 0;
    if (!NEGATIVE(g->selectedTrackInDivision)) return;
    drive(g);
    if (on_map) {
        measure_distance(g);
        choose_position(g);
        steer(g);
    }
    find_ground(g);
}
