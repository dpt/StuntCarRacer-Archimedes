/*
 * One physics step for the player's car: updateGamePhysics and the routines
 * it calls. Comments give the original names where they differ.
 *
 * Words wrap at 16 bits in the original, so sums are narrowed with W().
 */
#include "physics.h"
#include "state.h"
#include "track.h"

#define ATTENUATION      0x107ca

#define GROUND           0x1000         /* height of the ground */

enum { FRONT_LEFT, FRONT_RIGHT, REAR };

/* ---- Wheels on the track ---- */

/* Mirror an 8-bit fraction. */
static int mirror(int v)
{
    v = LOW(-v);
    return v ? v : 0xff;
}

/* handleSegmentTransition: a wheel is on the segment before or after. */
static void change_segment(game_state *g)
{
    int back;

    back = NEGATIVE(HIGH(g->forwardPositionIntermediate) ^ g->reverseDirectionFlag);
    if (back) retreat_segment(g);
    else advance_segment(g);
    load_segment_configuration(g, g->currentSegmentIndex);
    if (!back != !NEGATIVE(g->reverseDirectionFlag)) {
        g->segmentDataIndexScaled = LOW(g->trackSegmentLimit - 4);
        if (g->forwardPositionIntermediate < 0) return;
    } else {
        g->segmentDataIndexScaled = 0;
        if (g->forwardPositionIntermediate >= 0) return;
    }
    g->forwardPositionIntermediate = (g->forwardPositionIntermediate & ~0xff)
                                  | mirror(LOW(g->forwardPositionIntermediate));
    g->lateralTrackPosition = mirror(g->lateralTrackPosition);
}

/* Multiply by an 8-bit fraction, rounding negative results as the original does. */
static int blend(int v, int fraction)
{
    v = W(v);
    if (v >= 0) return v * fraction;
    return -(-v * fraction & ~0xff);
}

/* calculateBilinearTrackInterpolation */
int surface_height(game_state *g, const int *point)
{
    int near, difference;

    near = W(point[1] - point[0]) * g->lateralTrackPosition + point[0] * 256;
    difference = W(point[3] - point[2]) * g->lateralTrackPosition + point[2] * 256 - near;
    if (difference >= 0x8000 || difference <= -0x8000)
        difference = blend(difference >> 3, LOW(g->forwardPositionIntermediate)) * 8;
    else
        difference = blend(difference, LOW(g->forwardPositionIntermediate));
    return (difference >> 8) + near;
}

/*
 * checkLateralBoundsAndBounce: a wheel just off the edge hangs a little lower.
 * Farther out it is over the ground, and renderingOrderMode counts such wheels
 * from its top bit down.
 */
static int edge_height(game_state *g, int height)
{
    int distance, lower;

    distance = g->lateralPositionOutOfBounds;
    if (distance >= 0) distance = W(0x180 - distance);
    distance = absolute(distance);
    lower = height - (LOW(distance) << 4) - 0x100;
    if (distance > 0x30 || lower < GROUND) {
        g->renderingOrderMode = g->renderingOrderMode >> 1 | 0x80;
        return GROUND;
    }
    g->wheelBouncePhaseAccumulator =
        NEGATIVE(HIGH(g->lateralPositionOutOfBounds) ^ g->reverseDirectionFlag) ? 0x80 : 0x40;
    return lower;
}

/* updateWheelHeightsFromTrack, updateCarWorldPositionCoordinate */
static void update_wheel_heights(game_state *g)
{
    int point[4], smooth, wheel, v, i, first;

    v = g->cameraAngle[X] >> 8;
    smooth = (v > -6 && v < 6) || v == -0x80;   /* the original cannot negate -0x80 */
    g->currentSegmentIndex = g->playerSegmentIndex;
    load_segment_configuration(g, g->currentSegmentIndex);
    g->renderingOrderMode = 0;
    for (wheel = REAR; wheel >= FRONT_LEFT; wheel--) {
        if (g->currentSegmentIndex != g->playerSegmentIndex) {
            g->currentSegmentIndex = g->playerSegmentIndex;
            load_segment_configuration(g, g->currentSegmentIndex);
        }
        v = W((g->wheelCornerX[wheel] >> 4) + g->lateralRoadPosition);
        if (v >= 0 && v < 0x180) {
            v = scale(v, g->segmentOrientationPrimary << 7);
            if (v > 0xff) v = 0xff;
        } else {
            g->wheelOutOfLateralBoundsFlag |= 0x80;
            g->lateralPositionOutOfBounds = v;
            v = v < 0 ? 0 : 0xff;
        }
        g->lateralTrackPosition = v;
        if (wheel == REAR)
            g->playerLateralPosition = NEGATIVE(g->reverseDirectionFlag) ? v ^ 0xff : v;

        v = scale(g->wheelCornerY[wheel] >> 3, g->segmentOrientationAlternate << 7);
        v = W(v + g->forwardRoadPosition);
        g->forwardPositionIntermediate = v;
        g->segmentDataIndexScaled = LOW(HIGH(v) << 1);
        if (NEGATIVE(g->segmentDataIndexScaled)
            || g->segmentDataIndexScaled >= (int8_t) g->maxSegmentIndex) change_segment(g);

        if (NEGATIVE(g->reverseDirectionFlag)) {
            first = g->trackSegmentLimit - g->segmentDataIndexScaled - 4;
            for (i = 0; i < 4; i++) point[3 - i] = track_point(g, LOW(first + i));
        } else {
            for (i = 0; i < 4; i++) point[i] = track_point(g, LOW(g->segmentDataIndexScaled + i));
        }
        v = surface_height(g, point);
        if (NEGATIVE(g->wheelOutOfLateralBoundsFlag)) v = edge_height(g, v);
        g->wheelOutOfLateralBoundsFlag &= 0x7f;
        /* At low speed, smooth out the bumps. */
        if (g->carSpeedMagnitude < 0x0a00 && smooth)
            v = (int) (((uint64_t) (uint32_t) v + (uint32_t) g->wheelHeight[wheel]) >> 1);
        g->wheelHeight[wheel] = v;
    }
}

/* ---- Rotation ---- */

static void multiply_matrix(game_state *g, int first, int last, int step, int by)
{
    for (; first <= last; first += step) g->matrix[first] = scale(g->matrix[first], by);
}

/* calculateTransformMatrices. Entries are numbered in words from lbL00DB30. */
void calculate_matrices(game_state *g)
{
    int *m, sin_x, cos_x, sin_z, cos_z, angle;

    m = g->matrix;
    m[0x02] = m[0x06] = m[0x07] = m[0x0a] = m[0x0b] = sine(g->cameraAngle[Y]);
    m[0x03] = m[0x08] = m[0x09] = m[0x0c] = m[0x0d] = cosine(g->cameraAngle[Y]);
    angle = g->cameraAngle[Y] - g->segmentTargetAngle;
    m[0x1a] = m[0x21] = m[0x22] = sine(angle);
    m[0x1c] = m[0x1f] = m[0x23] = cosine(angle);
    m[0x04] = sin_x = sine(g->cameraAngle[X]);
    m[0x05] = m[0x0e] = m[0x0f] = cos_x = cosine(g->cameraAngle[X]);
    m[0x11] = cos_z = cosine(g->cameraAngle[Z]);
    m[0x10] = sin_z = sine(g->cameraAngle[Z]);

    multiply_matrix(g, 0x06, 0x09, 1, sin_x);
    multiply_matrix(g, 0x1a, 0x1c, 2, sin_x);
    m[0x00] = m[0x06];
    m[0x01] = m[0x08];
    multiply_matrix(g, 0x02, 0x03, 1, cos_x);
    multiply_matrix(g, 0x22, 0x23, 1, cos_x);
    multiply_matrix(g, 0x06, 0x0e, 2, sin_z);
    multiply_matrix(g, 0x1a, 0x1c, 2, sin_z);
    multiply_matrix(g, 0x07, 0x0f, 2, cos_z);
    multiply_matrix(g, 0x1f, 0x21, 2, cos_z);

    m[0x14] = W(m[0x0c] - m[0x07]);
    m[0x15] = W(-m[0x09] - m[0x0a]);
    m[0x16] = W(m[0x0d] + m[0x06]);
    m[0x17] = W(m[0x08] - m[0x0b]);
    m[0x18] = W(-m[0x0e]);
    m[0x12] = W(-m[0x10]);
}

/* calculateWheelCornerPositions */
static void calculate_wheel_corners(game_state *g)
{
    const int *m;
    int        side_x, side_y, x, y;

    m = g->matrix;
    side_x = W((m[0x1f] >> 1) - (m[0x1a] >> 1)) >> 5;
    side_y = W((m[0x1c] >> 1) - (m[0x21] >> 1)) >> 5;
    x = m[0x22] >> 5;
    y = m[0x23] >> 5;
    g->wheelCornerX[REAR] = -x;
    g->wheelCornerY[REAR] = -y;
    g->wheelCornerX[FRONT_LEFT] = x - side_x;
    g->wheelCornerY[FRONT_LEFT] = y - side_y;
    g->wheelCornerX[FRONT_RIGHT] = x + side_x;
    g->wheelCornerY[FRONT_RIGHT] = y + side_y;
}

static int dot(game_state *g, const int *v, int a, int b, int c)
{
    return W(scale(v[0], g->matrix[a]) + scale(v[1], g->matrix[b]) + scale(v[2], g->matrix[c]));
}

/* transformWorldCoordinates. The original leaves the y component alone. */
static void calculate_local_velocity(game_state *g)
{
    g->carLocalVelocity[X] = dot(g, g->worldSpeed, 0x16, 0x18, 0x17);
    g->carLocalVelocity[Z] = dot(g, g->worldSpeed, 0x02, 0x04, 0x03);
}

/* calculateViewAngles: gravity along the car's axes */
static void calculate_gravity(game_state *g)
{
    g->baseRollAngle = scale(-0x13d, g->matrix[0x0f]);
    g->additionalYawOffset = scale(-0x13d, g->matrix[0x04]);
    g->baseTargetRoll = scale(0x13d, g->matrix[0x0e]);
}

/* calculateSecondaryCoordinates */
static void calculate_world_acceleration(game_state *g)
{
    int force[3];

    force[0] = g->adjustedRollAngle;
    force[1] = g->adjustedPitchAngle;
    force[2] = g->adjustedYawAngle;
    g->worldAcceleration[X] = dot(g, force, 0x16, 0x14, 0x02);
    g->worldAcceleration[Y] = dot(g, force, 0x18, 0x0f, 0x04);
    g->worldAcceleration[Z] = dot(g, force, 0x17, 0x15, 0x03);
}

/* calculateTertiaryCoordinates */
static void calculate_angular_velocity(game_state *g)
{
    const int *m, *r;
    int       *v;

    m = g->matrix;
    r = g->rotationSpeed;
    v = g->transformedAngularVelocity;
    v[X] = W(scale(r[X], m[0x11]) + scale(r[Y], m[0x12]));
    v[Y] = W(scale(r[X], m[0x10]) + scale(r[Y], m[0x11]));
    v[Z] = W(scale(v[Y], m[0x04]) + r[Z]);
}

/* ---- Steering ---- */

static void update_wheel_speed(game_state *g)
{
    int speed;

    speed = absolute(g->carLocalVelocity[Z]);
    g->carSpeedMagnitude = W(speed);
    if (!g->wheelMovementActive) {
        g->wheelSpeed -= g->wheelSpeed >> 5;
    } else if (speed < 0x800) {
        g->wheelSpeed = speed << 3 & 0xffff;
    } else {
        speed = speed * 2 + 0x3000;
        g->wheelSpeed = speed > 0xffff ? 0xff00 : speed;
    }
}

/* Turn the car directly towards the road's direction. */
static void steer_to_road(game_state *g, int angle)
{
    int distance, turn, strength;

    g->steeringInputDirection = HIGH(angle);
    distance = g->segmentProgressDistance;
    turn = W(distance - 0x1e00);
    if (distance < 0x100 || turn < 0) {
        strength = distance < 0x100 ? distance : 0xff;
        turn = W(absolute(g->carLocalVelocity[Z]) + 0x0a00);
        if (turn < 0) turn = 0x7f00;
        turn = scale(turn, strength << 7) >> 7;
        if (LOW(turn) == 0) turn++;
    }
    if (angle < 0) turn = -turn;
    g->cameraAngle[Y] = W(g->cameraAngle[Y] + per_step(turn));
}

static void calculate_steering(game_state *g)
{
    static const int16_t offset[3] = { 0, 0xd9, -0xd9 };
    int                  angle, distance, response, amount, steered, opposite;

    g->currentSegmentIndex = g->playerSegmentIndex;
    load_segment_configuration(g, g->currentSegmentIndex);
    angle = W(g->segmentTargetAngle - g->cameraAngle[Y]) ^ g->reverseDirectionFlag << 8;
    if (NEGATIVE(g->segmentSteeringFlags))
        angle += offset[g->trackDirectionInversionFlag == g->reverseDirectionFlag ? 1 : 2];
    angle = W(angle);
    distance = absolute(angle) & 0xffff;
    g->segmentProgressDistance = distance;
    g->steeringScaleFactor = distance < 0x800 ? distance << 4 : 0x7fff;
    if (LOW(g->trackModeParameter - HIGH(g->trackProgressionByte)) < 2) {
        advance_segment(g);
        load_segment_configuration(g, g->currentSegmentIndex);
    }
    g->trackDirectionMultiplier = g->trackDirectionInversionFlag ^ g->reverseDirectionFlag;

    response = 0;
    amount = g->segmentBaseSteeringOffset;
    steered = 1;
    if (g->steeringInputDirection) {
        opposite = NEGATIVE(HIGH(angle) ^ g->steeringInputDirection);
        if (!NEGATIVE(g->segmentSteeringFlags)) {
            if (!opposite) amount += HIGH(g->steeringScaleFactor);
        } else if (NEGATIVE(g->steeringInputDirection ^ g->trackDirectionMultiplier)) {
            g->steeringInputDirection = g->trackDirectionMultiplier;
            amount -= 0x23;
        } else {
            amount += 0x2d;
            if (!opposite) amount += HIGH(g->steeringScaleFactor);
        }
    } else if (NEGATIVE(g->segmentSteeringFlags)) {
        g->steeringInputDirection = g->trackDirectionMultiplier;
    } else {
        steered = 0;
    }
    if (!steered) {
        steer_to_road(g, angle);
    } else {
        response = scale(g->carLocalVelocity[Z], LOW(amount) << 7);
        if (NEGATIVE(g->steeringInputDirection)) response = W(-response);
        response >>= 3;
        if (distance >= 0x1e00) steer_to_road(g, angle);
    }
    g->angularAcceleration[Y] = g->wheelMovementActive ? W(response - g->rotationSpeed[Y]) : 0;
}

/* ---- Suspension ---- */

/* calculateExpectedTrackSurfaceHeights: the height of each wheel's mounting */
static void calculate_wheel_mountings(game_state *g)
{
    int pitch, roll, y;

    pitch = sine(g->cameraAngle[X]) * 16;
    roll = sine(g->cameraAngle[Z]) * 8;
    y = g->cameraWorld[Y];
    g->trackSurface[REAR] = (y - pitch) >> 8;
    g->trackSurface[FRONT_RIGHT] = (y + pitch - roll) >> 8;
    g->trackSurface[FRONT_LEFT] = (y + pitch + roll) >> 8;
}

static void update_wheel(game_state *g, int wheel)
{
    int travel, velocity, old, excess, force;

    travel = g->wheelHeight[wheel] - g->trackSurface[wheel] - g->trackOffsetAdjustment;
    g->suspensionTravel[wheel] = travel;
    if (travel < -0x300) travel = -0x300;
    if (travel > 0x1400) travel = 0x1400;
    g->clampedSuspension[wheel] = travel;
    velocity = W(travel - g->previousSuspension[wheel]);     /* applyMomentumAmplification */
    velocity = W((velocity * (0x114 * FRAMERATE_MULTIPLIER) >> 8) + travel);
    g->previousSuspension[wheel] = travel;
    if (velocity < 0) {
        g->suspensionVelocity[wheel] = 0;
        g->highCompressionFrameCount = 0;
        return;
    }
    old = g->suspensionVelocity[wheel];
    g->suspensionVelocity[wheel] = velocity;
    if (velocity >= 0x400 && old < 0x200) g->hardImpactCount++;

    excess = W(velocity - (g->trackWidthMultiplier << 8));
    if (excess < 0x700) {
        g->highCompressionFrameCount = 0;
        return;
    }
    if (excess >= g->maxCompressionVelocity) g->maxCompressionVelocity = excess;
    if (!NEGATIVE(g->frameThrottleFlag)) {
        g->highCompressionFrameCount = LOW(g->highCompressionFrameCount + 1);
        if ((int8_t) g->highCompressionFrameCount < (int8_t) g->damageFrameLimit) {
            force = (excess - 0x600) >> 8;
            force += (force >> 1) + g->accumulatedForce[wheel];
            g->accumulatedForce[wheel] = force > 0xff ? 0xff : force;
            g->damageAccumulationActive = 0x80;
        }
    }
    if (velocity >= 0x1200) g->suspensionVelocity[wheel] = 0x1200 - 1;
}

/* The size of a displacement, limited to 8 bits. */
static int limit_displacement(int v)
{
    v = absolute(v);
    if (v >= 0x100) return 0xff;
    return LOW(v);
}

static int spring_angle(game_state *g, int component, int sign)
{
    if (sign < 0) component = -component;
    return scale(g->averageWheelVelocity, W(component * 128));
}

/* calculateSuspensionSpringForces */
static void calculate_spring_forces(game_state *g)
{
    const uint8_t *attenuation;
    const int     *t;
    int            pitch, roll, along;

    attenuation = game_data + ATTENUATION;
    t = g->suspensionTravel;
    g->pitchReferenceZero = 0;
    pitch = W((((t[FRONT_LEFT] + t[FRONT_RIGHT]) >> 1) - t[REAR]) >> 4);
    g->pitchDisplacement = W(pitch ^ 0x8000);
    pitch = limit_displacement(pitch);
    roll = W((t[FRONT_LEFT] - t[FRONT_RIGHT]) >> 3);
    g->rollDisplacement = roll;
    roll = limit_displacement(roll);
    along = attenuation[pitch >> 1];
    g->yawSpringComponent = pitch;
    g->pitchSpringComponent = along * attenuation[roll >> 1] >> 8;
    g->rollSpringComponent = along * roll >> 8;
    g->rollSpringAngle = spring_angle(g, g->rollSpringComponent, g->rollDisplacement);
    g->pitchSpringAngle = spring_angle(g, g->pitchSpringComponent, 0);
    g->yawSpringAngle = spring_angle(g, g->yawSpringComponent, g->pitchDisplacement);
}

/* A car in the air tips forward. */
static void tip_forward(game_state *g)
{
    int rate;

    rate = -0x80;
    if (g->cameraAngle[X] >= 0x1000) rate = -0x100;
    if (g->cameraAngle[X] < 0) {
        if (g->currentTrackID == 4) rate = -8;
        else if (g->currentTrackID != 7) return;
    }
    rate = W(rate - g->targetPitchRate);
    if (rate >= 0) return;
    if (g->rotationSpeed[X] >= -0x100) g->targetPitchRate = rate;
}

/* ---- Lowering the car on to the track ---- */

/* adjustCarHeightToTrack: returns the height left to drop, as a signed byte */
static int lower_car(game_state *g, int target)
{
    int height, pull;

    height = W(g->carHeightPosition - g->trackSurfaceHeight - (target << 8));
    pull = W((height >> 3) - 0x100);
    if (pull < 0 && pull < -0x200) pull = -0x200;
    g->pitchSpringAngle = W(g->pitchSpringAngle - pull);
    return (int8_t) (HIGH(height) + 2);
}

/* updateRaceStartRoll: returns true when the car has finished rolling level */
static int roll_car(game_state *g, int rate)
{
    int target;

    target = 0x0c;
    if (NEGATIVE(g->trackSideIndicator)) {
        rate = -rate;
        target = 0xf4;
    }
    if (HIGH(g->raceStartRoll) != target)
        g->raceStartRoll = W(g->raceStartRoll + per_step(W(rate * 256)));
    g->cameraAngle[Z] = W(g->raceStartRoll - (g->offsetFromRoadCenter * 32));
    g->targetPitchRate = 0;
    return HIGH(g->raceStartRoll) == target;
}

/* handleRaceStartCountdown. The two-computer track swap is left out. */
static void update_race_start(game_state *g)
{
    int timer;

    timer = g->raceStartTimer;
    if (timer == 0) return;
    if (timer >= 0xe5) {
        if (timer == 0xe5) {
            roll_car(g, 0);
            if (lower_car(g, 3) < 0) return;
        } else {
            g->raceStartRoll = NEGATIVE(g->trackSideIndicator) ? -0x2800 : 0x2800;
        }
        if (!NEGATIVE(g->frameThrottleFlag)) g->raceStartTimer--;
        return;
    }
    if (timer == 0xe4) {
        lower_car(g, 4);
        if (!roll_car(g, -1)) return;
        timer = LOW((next_random(&g->random) & 0x1f) + 0xa0);
        if (!NEGATIVE(g->selectedTrackInDivision)) timer = 0x8c;
        g->raceStartTimer = timer;
        if (g->crashRecoveryTimer) g->crashRecoveryTimer = 0x32;
        g->gameMessageActiveFlag = 0x80;
        g->gameMessageIndex = NEGATIVE(g->raceStartComplete) ? 0x3c : 0x2c;
        g->gameMessageMode = 4;
        return;
    }
    roll_car(g, 0);
    lower_car(g, 2);
    if (!NEGATIVE(g->frameThrottleFlag) && g->raceStartTimer > 1) g->raceStartTimer--;
    if (g->raceStartComplete ? g->raceActiveFlag : NEGATIVE(g->raceStartTimer)) return;
    g->raceStartTimer = 0;
    g->offTrackStateFlags = 0;
    g->gameMessageActiveFlag = 0;
    g->raceStartComplete = 0x80;
}

/* ---- Forces ---- */

/* applyOpponentCollisionForces */
static void apply_collision_forces(game_state *g)
{
    int v, i;

    if (g->collisionSoundCooldown) g->collisionSoundCooldown--;
    if (!g->collisionActiveFlag) return;
    g->collisionActiveFlag = 0;
    v = W(g->aiCurrentSpeed - g->forwardOpponentCollisionForce);
    g->aiCurrentSpeed = v < 0 ? 0 : v;
    v = g->verticalOpponentCollisionForce >> 4;
    for (i = 0; i < 3; i++) g->opponentWheelVelocity[i] = W(g->opponentWheelVelocity[i] - v);
    g->rollSpringAngle = W(g->rollSpringAngle + g->lateralOpponentCollisionForce);
    g->pitchSpringAngle = W(g->pitchSpringAngle + g->verticalOpponentCollisionForce);
    g->yawSpringAngle = W(g->yawSpringAngle + g->forwardOpponentCollisionForce);
    g->lateralOpponentCollisionForce = 0;
    g->verticalOpponentCollisionForce = 0;
    g->forwardOpponentCollisionForce = 0;
    if (g->collisionSoundCooldown) return;
    play_sample(g, 2);
    g->collisionSoundCooldown = 5 * FRAMERATE_MULTIPLIER;
}

static void play_impact(game_state *g)
{
    int volume;

    if (g->impactSoundCooldownTimer) g->impactSoundCooldownTimer--;
    if (!g->hardImpactCount) return;
    volume = HIGH(g->maxCompressionVelocity);
    if (volume < 7) volume = 7;
    volume = LOW(volume << 2);
    g->sampleImpactVolume = volume > 0x40 ? 0x40 : volume;
    if (g->impactSoundCooldownTimer) return;
    play_sample(g, 3);
    g->impactSoundCooldownTimer = 5 * FRAMERATE_MULTIPLIER;
}

/* updateWheelSuspensionPhysics */
static void update_suspension(game_state *g)
{
    const int *velocity;
    int        front, tilt, roll;

    velocity = g->suspensionVelocity;
    g->hardImpactCount = 0;
    g->maxCompressionVelocity = LOW(g->maxCompressionVelocity);
    update_wheel(g, FRONT_LEFT);
    update_wheel(g, FRONT_RIGHT);
    update_wheel(g, REAR);
    front = W(velocity[FRONT_LEFT] + velocity[FRONT_RIGHT]) >> 1;
    g->averageWheelVelocity = W(front + velocity[REAR]) >> 1;
    calculate_spring_forces(g);

    tilt = W(velocity[FRONT_LEFT] - velocity[FRONT_RIGHT]);
    roll = absolute(W(tilt * 3));
    if (roll > 0x1000) roll = 0x1000;
    g->targetRollRate = tilt < 0 ? W(-roll) : roll;
    g->targetPitchRate = W(front - velocity[REAR]);
    g->wheelMovementActive = HIGH(g->averageWheelVelocity) | LOW(g->averageWheelVelocity);
    if (!g->wheelMovementActive && !g->raceStartTimer) tip_forward(g);
    update_race_start(g);
    g->trackYawSpringAngle = g->yawSpringAngle;
    apply_collision_forces(g);
    play_impact(g);
}

/* getSteeringMultiplier: the most force that the tyres can pass to the road */
static int grip(game_state *g)
{
    return g->wheelMovementActive ? g->pitchSpringAngle << 1 & 0xffff : 0;
}

/* updateCarOrientation, calculateRollAngleTransition */
static void calculate_forces(game_state *g)
{
    int drive, limit, side, v;

    g->adjustedPitchAngle = W(g->baseRollAngle + g->pitchSpringAngle);
    drive = g->gasOutputAccumulatorValue;
    v = HIGH(drive) | HIGH(g->carLocalVelocity[Z]);
    if (!NEGATIVE(v) && LOW(drive)) drive = W(drive - v);
    limit = grip(g);
    if ((absolute(drive) & 0xffff) >= limit) drive = W(drive < 0 ? -limit : limit);
    g->gasOutputAccumulatorValue = drive;
    g->adjustedYawAngle = W(drive + g->yawSpringAngle + g->additionalYawOffset);

    side = W(g->baseTargetRoll + g->rollSpringAngle);
    if ((absolute(W(side - g->carLocalVelocity[X])) & 0xffff) >= limit) {
        g->adjustedRollAngle = W(g->carLocalVelocity[X] < 0 ? side + limit : side - limit);
        g->rollTransitionFlag = 0x80;
    } else {
        g->adjustedRollAngle = W(g->rollSpringAngle - g->carLocalVelocity[X]);
        g->rollTransitionFlag = 0;
    }
}

/* updateCollisionState: slow the car by drag, or by scraping along the ground */
static void apply_drag(game_state *g)
{
    int drag, shift, i, v;

    v = HIGH(g->trackYawSpringAngle);
    if (NEGATIVE(v)) v ^= 0xff;
    drag = 0x6000;
    if (g->wheelMovementActive && (v >= 3 || NEGATIVE(g->offTrackStateFlags))) {
        shift = 1;
    } else if ((g->wheelMovementActive && HIGH(g->trackOffsetAdjustment)) || g->raceStartTimer) {
        shift = 3;
    } else {
        shift = 5;
        drag = absolute(g->carLocalVelocity[X]);
        for (i = Y; i <= Z; i++) {
            v = absolute(g->carLocalVelocity[i]);
            if (v > drag) drag = v;
        }
        if (NEGATIVE(g->draftingTimer) && !NEGATIVE(g->opponentAheadFlag))
            drag = drag < 0x0a00 ? 0 : drag - 0x0a00;
    }
    for (i = X; i <= Z; i++) {
        v = g->worldSpeed[i] * drag >> 16 >> shift;
        g->worldAcceleration[i] = W(g->worldAcceleration[i] - v);
    }
}

/* updateVelocityDamping */
static void calculate_angular_acceleration(game_state *g)
{
    int shift, pitch;

    shift = g->wheelMovementActive ? 1 : 4;
    pitch = g->targetPitchRate - (g->rotationSpeed[X] >> shift);
    if (g->wheelMovementActive) pitch += g->adjustedYawAngle >> 2;
    g->angularAcceleration[X] = W(pitch);
    g->angularAcceleration[Z] = W(g->targetRollRate - (g->rotationSpeed[Z] >> shift));
}

/* ---- Integration ---- */

/* applyVelocityIntegration, integrateVelocityComponents */
static void integrate(int *speed, const int *acceleration)
{
    int i;

    for (i = X; i <= Z; i++) speed[i] = W(speed[i] + per_step(acceleration[i]));
}

/* Keep one camera angle within limits, stopping the rotation past them. */
static void limit_angle(game_state *g, int axis, int highest, int lowest)
{
    int angle, limit;

    angle = g->cameraAngle[axis];
    if (angle >= 0 ? angle <= highest : angle > lowest) return;
    limit = angle >= 0 ? highest : lowest;
    g->cameraAngle[axis] = limit;
    if ((limit ^ g->rotationSpeed[axis]) >= 0) g->rotationSpeed[axis] = 0;
}

/* updateWorldPosition */
static void update_position(game_state *g)
{
    int i, highest, lowest, v;

    g->cameraWorld[X] += per_step(g->worldSpeed[X]) * 64;
    g->cameraWorld[Y] += per_step(g->worldSpeed[Y]) * 128;
    g->cameraWorld[Z] += per_step(g->worldSpeed[Z]) * 64;
    if (g->cameraWorld[Y] >> 16 >= 1000)
        g->cameraWorld[Y] = 1000 << 16 | (g->cameraWorld[Y] & 0xffff);
    for (i = X; i <= Z; i++)
        g->cameraAngle[i] = W(g->cameraAngle[i] + per_step(g->transformedAngularVelocity[i]));

    highest = 0x2c00;
    lowest = -0x2d00;
    if (NEGATIVE(g->raceCompletionCheckFlag) && g->renderingOrderMode == 0xe0) {
        highest = 0x0a00;
        lowest = -0x0b00;
    }
    limit_angle(g, X, highest, lowest);
    limit_angle(g, Z, highest, lowest);
    v = g->cameraAngle[X] >> 8;
    g->steepPitchFlag &= 0x7f;
    if (v >= 0x0f || v <= -0x0f) g->steepPitchFlag |= 0x80;
    g->viewportCenterY = W(-g->cameraAngle[X]);
}

void update_game_physics(game_state *g)
{
    calculate_matrices(g);
    calculate_wheel_corners(g);
    update_wheel_heights(g);
    calculate_wheel_mountings(g);
    calculate_local_velocity(g);
    update_wheel_speed(g);
    calculate_gravity(g);
    update_suspension(g);
    if (g->frameProcessingFlag) {
        calculate_forces(g);
        calculate_steering(g);
        calculate_world_acceleration(g);
        apply_drag(g);
        calculate_angular_acceleration(g);
        integrate(g->rotationSpeed, g->angularAcceleration);
        calculate_angular_velocity(g);
    }
    integrate(g->worldSpeed, g->worldAcceleration);
    update_position(g);
}
