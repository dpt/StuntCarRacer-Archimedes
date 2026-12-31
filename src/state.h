/*
 * Everything that belongs to one game. Each routine that needs it takes a
 * pointer to it, so several games can exist at once. What they share is made
 * from the original's data by maths_init() and load_graphics(), and does not
 * change after that.
 *
 * In STATE, names and offsets are those of the original program, so that tests can copy
 * values between the two. Every value is held in an int: signed words are
 * always sign-extended, and unsigned words and bytes always zero-extended.
 * Flags use bit 7 of a byte, as in the original.
 */
#ifndef STATE_H
#define STATE_H

#include <stdint.h>
#include "maths.h"

/*
 * X(kind, name, offset, count): kind is L (signed 32-bit), W (signed 16-bit),
 * U (unsigned 16-bit) or B (unsigned 8-bit).
 *
 * Wheel arrays are in the order front left, front right, rear.
 * Vectors are in the order x, y, z.
 *
 * The large arrays are last, because an ARM load reaches only 4K from its base.
 */
#define STATE(X) \
    X(U, sampleGrindPeriod,                0x0cfe2, 1) \
    X(B, sampleImpactVolume,               0x0d005, 1) \
    X(B, audioSample4Volume,               0x0d015, 1) \
    X(U, sampleGroundCollisionPeriod,      0x0d032, 1) \
    X(B, gasInputIntensityValue,           0x0d3fa, 1) \
    X(B, gasInputAccumulatorValue,         0x0d3fb, 1) \
    X(B, aiBaseSpeedHigh,                  0x0d3fc, 1) \
    X(B, aiBaseSpeedLow,                   0x0d3fd, 1) \
    X(B, fuelConsumptionRate,              0x0d3fe, 1) \
    X(B, trackWidthMultiplier,             0x0d401, 1) \
    X(B, trackViewOffsetX,                 0x0d404, 1) \
    X(B, trackViewOffsetY,                 0x0d406, 1) \
    X(B, subGridOffsetX,                   0x0d407, 1) \
    X(B, subGridOffsetZ,                   0x0d409, 1) \
    X(W, trackProgressionByte,             0x0d40a, 1) \
    X(W, opponentSubSegmentProgress,       0x0d40c, 1) \
    X(W, trackProgressionOffset,           0x0d40e, 1) \
    X(W, forwardRoadPosition,              0x0d410, 1) /* lbW00D410 */ \
    X(B, playerSegmentIndex,               0x0d41c, 1) \
    X(B, opponentSegmentIndex,             0x0d41d, 1) \
    X(B, lapCrossingDetectionFlag,         0x0d41e, 2) \
    X(B, lapCounter,                       0x0d420, 2) /* player1LapCounter */ \
    X(W, baseCoordinateX,                  0x0d422, 1) /* low byte: cameraGridOffsetXLow */ \
    X(W, baseCoordinateY,                  0x0d426, 1) /* low byte: cameraGridOffsetZLow */ \
    X(B, cameraGridOffsetXHigh,            0x0d42e, 1) \
    X(B, cameraGridOffsetZHigh,            0x0d432, 1) \
    X(B, opponentSpeedFractional,          0x0d43c, 1) \
    X(B, fuelConsumptionTimer,             0x0d43d, 1) \
    X(B, drawBridgeActive,                 0x0d43f, 1) \
    X(B, restartTimerCountdown,            0x0d441, 1) \
    X(B, framesToProcess,                  0x0d442, 1) \
    X(B, aiEnabled,                        0x0d444, 1) \
    X(B, boundaryCollisionDirectionFlag,   0x0d445, 1) \
    X(B, collisionActiveFlag,              0x0d446, 1) \
    X(B, inputStateFlags,                  0x0d447, 1) \
    X(B, segmentSteeringFlags,             0x0d44d, 1) \
    X(B, accumulatedForce,                 0x0d44f, 3) \
    X(B, damageAccumulationActive,         0x0d454, 1) \
    X(B, accumulatedCarDamage,             0x0d455, 1) \
    X(B, highCompressionFrameCount,        0x0d456, 1) \
    X(B, segmentDepthCounter,              0x0d458, 1) \
    X(B, trackSegmentLimitDoubled,         0x0d459, 1) \
    X(B, maxSegmentIndexDoubled,           0x0d45a, 1) \
    X(B, trackDirectionMultiplier,         0x0d45d, 1) \
    X(B, renderingLoopIndex,               0x0d460, 1) \
    X(B, boostActiveFlag,                  0x0d462, 1) \
    X(B, wheelOutOfLateralBoundsFlag,      0x0d465, 1) \
    X(B, flameAnimationFrame,              0x0d469, 1) \
    X(B, trackModeParameter,               0x0d46a, 1) \
    X(B, blinkCountdownTimer,              0x0d46c, 1) \
    X(B, frameBufferSyncMask,              0x0d46f, 1) \
    X(B, raceActiveFlag,                   0x0d470, 1) \
    X(B, drawBridgeUpdateFlag,             0x0d471, 1) \
    X(B, frameProcessingFlag,              0x0d472, 1) \
    X(B, majorImpactCooldownTimer,         0x0d473, 1) \
    X(B, crashRecoveryTimer,               0x0d474, 1) \
    X(B, raceCompletionCheckFlag,          0x0d475, 1) \
    X(B, geometryFormatFlag,               0x0d479, 1) \
    X(B, segmentOrientationPrimary,        0x0d47b, 1) \
    X(B, hardImpactCount,                  0x0d47d, 1) \
    X(B, wheelMovementActive,              0x0d47e, 1) \
    X(B, currentSegmentIndex,              0x0d485, 1) \
    X(B, trackGeometryTypeIndex,           0x0d486, 1) \
    X(B, blinkFlag,                        0x0d488, 1) \
    X(B, gameMessageActiveFlag,            0x0d48e, 1) \
    X(B, maxBoostFuel,                     0x0d495, 1) \
    X(B, trackSegmentLimit,                0x0d497, 1) \
    X(B, maxSegmentIndex,                  0x0d498, 1) \
    X(B, maxLapsForRace,                   0x0d499, 1) \
    X(B, renderingOrderMode,               0x0d49a, 1) \
    X(B, lastValidSegmentIndex,            0x0d49b, 1) \
    X(B, offTrackStateFlags,               0x0d49c, 1) \
    X(B, aiPatternControlFlags,            0x0d49d, 1) \
    X(B, prevSegmentDepthCounter,          0x0d49e, 1) \
    X(B, prevTrackProgressionOffset,       0x0d49f, 1) \
    X(B, playerLateralPosition,            0x0d4a1, 1) \
    X(B, segmentDataIndexScaled,           0x0d4a3, 1) \
    X(B, pauseState,                       0x0d4a4, 1) \
    X(B, opponentRearSegment,              0x0d4a6, 1) /* lbB00D4A6 */ \
    X(B, opponentTargetLateralPosition,    0x0d4a7, 1) \
    X(B, accelerationStateFlag,            0x0d4a8, 1) \
    X(B, framesSinceCopperlistUpdate,      0x0d4a9, 1) \
    X(B, steepPitchFlag,                   0x0d4ab, 1) /* lbB00D4AB */ \
    X(B, frameCounter,                     0x0d4ac, 1) \
    X(B, raceCompletionState,              0x0d4af, 1) \
    X(B, drawBridgeAnimationPhase,         0x0d4b0, 1) \
    X(B, displayFlags,                     0x0d4b1, 1) \
    X(B, raceWinnerBits,                   0x0d4b2, 1) \
    X(B, raceOutcomeFlags,                 0x0d4b4, 1) \
    X(B, savedHoleRenderingPosition,       0x0d4b5, 1) \
    X(B, targetDamageLevel,                0x0d4b6, 1) \
    X(B, opponentAheadFlag,                0x0d4b8, 1) \
    X(B, curveSmoothingFlag,               0x0d4ba, 1) \
    X(B, aiMovementOverride,               0x0d4bd, 1) \
    X(B, opponentSegmentOffset1,           0x0d4be, 1) \
    X(B, opponentSegmentOffset2,           0x0d4bf, 1) \
    X(B, aiActionTimer,                    0x0d4c0, 1) \
    X(B, rollTransitionFlag,               0x0d4c1, 1) \
    X(B, aiPatternOffset,                  0x0d4c2, 1) \
    X(B, opponentCollisionTimer,           0x0d4c3, 1) \
    X(B, raceStartComplete,                0x0d4c4, 1) \
    X(B, steeringInputDirection,           0x0d4c6, 1) \
    X(B, draftingTimer,                    0x0d4c7, 1) \
    X(B, frameBufferToggle,                0x0d4c8, 1) \
    X(B, lapTimeDisplayDuration,           0x0d4cc, 1) \
    X(B, frameThrottleFlag,                0x0d4cd, 1) \
    X(B, frameThrottleAccumulator,         0x0d4cf, 1) \
    X(B, offRoadSideFlags,                 0x0d4d1, 1) \
    X(B, segmentBaseSteeringOffset,        0x0d4d4, 1) \
    X(B, segmentOrientationAlternate,      0x0d4d9, 1) \
    X(B, wheelBouncePhaseAccumulator,      0x0d4da, 1) \
    X(B, wheelRotationFrame,               0x0d4db, 1) \
    X(B, segmentAlternateFlag,             0x0d4dc, 1) \
    X(B, wheelBaseHeight,                  0x0d4dd, 1) \
    X(B, raceStartTimer,                   0x0d4df, 1) \
    X(B, trackSideIndicator,               0x0d4e1, 1) \
    X(B, wheelAnimationAccumulator,        0x0d4e3, 1) \
    X(B, chainLiftVelocity,                0x0d4e9, 1) \
    X(B, chainVerticalPosition,            0x0d4ea, 1) \
    X(B, opponentCollisionActive,          0x0d4eb, 1) \
    X(B, opponentLateralPosition,          0x0d4ed, 1) \
    X(W, aiCurrentSpeed,                   0x0d4ee, 1) \
    X(W, aiTargetSpeed,                    0x0d4f0, 1) \
    X(B, trackHeightDifference,            0x0d4f2, 1) /* quarter turns, not a height */ \
    X(W, enginePitchDelta,                 0x0d4f4, 1) \
    X(W, cameraHeightBaseline,             0x0d4fa, 1) \
    X(W, raceStartRoll,                    0x0d500, 1) \
    X(W, segmentBezierOffset1,             0x0d50e, 1) \
    X(W, segmentBezierOffset2,             0x0d510, 1) \
    X(W, previousSpeedBarLength,           0x0d520, 1) \
    X(W, lateralPositionOutOfBounds,       0x0d522, 1) \
    X(W, opponentRearDistance,             0x0d524, 1) /* lbB00D524 */ \
    X(U, visibilityAccumulator,            0x0d526, 1) \
    X(U, prevVisibilityAccumulator,        0x0d528, 1) \
    X(U, segmentProgressDistance,          0x0d52a, 1) \
    X(W, cameraYawPerspectiveOffset,       0x0d52e, 1) \
    X(B, cameraRotationFlags,              0x0d530, 1) \
    X(B, reverseDirectionFlag,             0x0d532, 1) \
    X(W, enginePitchAccumulator,           0x0d534, 1) \
    X(U, opponentDistance,                 0x0d538, 1) \
    X(U, maxCompressionVelocity,           0x0d53a, 1) \
    X(U, steeringScaleFactor,              0x0d53c, 1) \
    X(W, playerDistanceDifference,         0x0d53e, 1) \
    X(W, forwardPositionIntermediate,      0x0d540, 1) /* low byte: segmentBlendParam */ \
    X(W, viewportCenterY,                  0x0d542, 1) \
    X(B, trackDirectionInversionFlag,      0x0d544, 1) \
    X(B, segmentSlopeFlags,                0x0d54a, 1) \
    X(B, lateralTrackPosition,             0x0d54d, 1) \
    X(W, offsetFromRoadCenter,             0x0d55a, 1) \
    X(W, lateralRoadPosition,              0x0d55c, 1) \
    X(W, trackSurfaceHeight,               0x0d55e, 1) \
    X(U, wheelSpeed,                       0x0d560, 1) \
    X(U, primaryGeometryOffset,            0x0d58c, 1) \
    X(U, alternateGeometryOffset,          0x0d590, 1) \
    X(L, trackSurface,                     0x0d594, 3) \
    X(L, trackOffsetAdjustment,            0x0d5a0, 1) /* byte 2: postWreckStateFlag */ \
    X(L, wheelHeight,                      0x0d5a4, 3) \
    X(L, suspensionTravel,                 0x0d5b0, 3) \
    X(U, geometryDatabaseOffset,           0x0d5bc, 1) \
    X(W, carHeightPosition,                0x0d5d0, 1) \
    X(L, cameraWorld,                      0x0d5d8, 3) \
    X(W, cameraAngle,                      0x0d5e4, 3) \
    X(W, worldSpeed,                       0x0d5ea, 3) \
    X(W, rotationSpeed,                    0x0d5f0, 3) \
    X(W, worldAcceleration,                0x0d5f6, 3) \
    X(W, angularAcceleration,              0x0d5fc, 3) \
    X(W, wheelCornerX,                     0x0d602, 3) \
    X(W, wheelCornerY,                     0x0d608, 3) \
    X(W, baseTargetRoll,                   0x0d60e, 1) \
    X(W, baseRollAngle,                    0x0d610, 1) \
    X(W, additionalYawOffset,              0x0d612, 1) \
    X(W, clampedSuspension,                0x0d614, 3) \
    X(W, previousSuspension,               0x0d61a, 3) \
    X(W, suspensionVelocity,               0x0d620, 3) \
    X(W, targetPitchRate,                  0x0d626, 1) \
    X(W, targetRollRate,                   0x0d628, 1) \
    X(W, gasOutputAccumulatorValue,        0x0d62a, 1) \
    X(W, carLocalVelocity,                 0x0d62c, 3) \
    X(W, adjustedRollAngle,                0x0d632, 1) \
    X(W, adjustedPitchAngle,               0x0d634, 1) \
    X(W, adjustedYawAngle,                 0x0d636, 1) \
    X(W, averageWheelVelocity,             0x0d638, 1) \
    X(W, transformedAngularVelocity,       0x0d63a, 3) \
    X(W, rollSpringAngle,                  0x0d640, 1) \
    X(W, pitchSpringAngle,                 0x0d642, 1) \
    X(W, yawSpringAngle,                   0x0d644, 1) \
    X(W, trackYawSpringAngle,              0x0d646, 1) /* lbW00D646 */ \
    X(W, rollDisplacement,                 0x0d648, 1) \
    X(W, pitchReferenceZero,               0x0d64a, 1) \
    X(W, pitchDisplacement,                0x0d64c, 1) \
    X(B, rollSpringComponent,              0x0d64e, 1) \
    X(B, pitchSpringComponent,             0x0d650, 1) \
    X(B, yawSpringComponent,               0x0d652, 1) \
    X(W, lateralOpponentCollisionForce,    0x0d654, 1) \
    X(W, verticalOpponentCollisionForce,   0x0d656, 1) \
    X(W, forwardOpponentCollisionForce,    0x0d658, 1) \
    X(W, segmentTargetAngle,               0x0d65a, 1) \
    X(W, carSpeedMagnitude,                0x0d65c, 1) \
    X(W, opponentWheelAcceleration,        0x0d65e, 3) /* opponentFrontWheelAccel */ \
    X(W, opponentWheelPosition,            0x0d666, 3) \
    X(W, opponentWheelHeight,              0x0d66e, 3) /* opponentFrontWheelHeightPrev */ \
    X(W, opponentWheelVelocity,            0x0d676, 3) \
    X(W, opponentWheelForce,               0x0d67e, 3) /* opponentWheelForceTotal */ \
    X(W, opponentGround,                   0x0d686, 3) /* boundsMinX */ \
    X(W, opponentCorner,                   0x0d864, 4) /* inputCoordX1 */ \
    X(B, holeRenderingPosition,            0x0e2cf, 1) \
    X(B, currentPlayerContext,             0x0e2d0, 1) \
    X(B, numTrackSegments,                 0x0e31a, 1) \
    X(B, playerSpawnSegment,               0x0e31b, 1) \
    X(B, lapApproachSegment,               0x0e31c, 1) \
    X(B, finishLineSegmentIndex,           0x0e31d, 1) \
    X(W, startWorldPosition,               0x0e31e, 1) \
    X(B, boostFuelLevel,                   0x0e320, 1) /* packed decimal */ \
    X(B, selectedTrackInDivision,          0x0e322, 1) \
    X(B, bestLapRecordHolder,              0x0e323, 1) \
    X(B, bestRaceRecordHolder,             0x0e324, 1) \
    X(B, opponentID,                       0x0e329, 1) \
    X(B, trackMetadataBuffer,              0x0e32a, 4) \
    X(B, obstacleCount,                    0x0e32e, 1) \
    X(B, trackFeatureCount,                0x0e32f, 1) \
    X(B, lapLineSegment,                   0x0e332, 1) \
    X(B, currentTrackID,                   0x0e333, 1) \
    X(B, currentRaceNumber,                0x0e335, 1) \
    X(B, gameMessageMode,                  0x4ff5a, 1) \
    X(B, gameMessageIndex,                 0x4ff5b, 1) \
    X(B, additionalPlayerCount,            0x50476, 1) \
    X(B, currentPlayerID,                  0x50479, 1) \
    X(B, creakingSoundCooldownTimer,       0x52fdb, 1) \
    X(B, impactSoundCooldownTimer,         0x539b6, 1) \
    X(B, grindSoundCooldownTimer,          0x539b7, 1) \
    X(L, savedRandomSeed1,                 0x54fb8, 1) \
    X(B, savedRandomSeed3,                 0x54fbc, 1) \
    X(B, aiLookAheadDistance,              0x555e0, 1) \
    X(B, aiCorneringSkill,                 0x555e1, 1) \
    X(B, damageFrameLimit,                 0x555e2, 1) \
    X(W, minBoundaryDistance,              0x557de, 1) \
    X(B, collisionSoundCooldown,           0x557e0, 1) \
    X(B, damageBarVerticalOffset,          0x57baa, 1) \
    X(W, rightWheelHeight,                 0x5ba76, 1) \
    X(W, leftWheelHeight,                  0x5baa6, 1) \
    X(W, trackCoordinatesX,                0x0d68e, 16) \
    X(W, trackCoordinatesY,                0x0d6ae, 16) \
    X(B, segmentProcessedFlags,            0x0d6d0, 128) \
    X(W, trackSegmentData,                 0x0d770, 122) \
    X(W, coordinateLookupTable,            0x0d8b0, 144) /* then transformedCoordinates1 and 2 */ \
    X(W, transformedVertexBounds,          0x0d9f0, 144) \
    X(W, matrix,                           0x0db30, 36) /* lbL00DB30 */ \
    X(B, trackSegmentGrid,                 0x0db80, 256) \
    X(U, debrisParticleXPositions,         0x0dc80, 32) \
    X(U, debrisParticleYPositions,         0x0dcc0, 32) \
    X(W, debrisParticleXVelocities,        0x0dd00, 32) \
    X(W, debrisParticleYVelocities,        0x0dd40, 32) \
    X(B, segmentGeometryIndices,           0x0ddc0, 100) \
    X(B, segmentAlternateGeometryIndices,  0x0de24, 100) \
    X(B, trackSegmentCoordinates,          0x0de88, 100) \
    X(B, trackSegmentPropertiesTable,      0x0deec, 100) \
    X(W, segmentInterpolationPoint1,       0x0df50, 100) \
    X(W, segmentInterpolationPoint2,       0x0e018, 100) \
    X(W, segmentWorldPositions,            0x0e0e0, 100) \
    X(B, obstacleSegmentIndices,           0x0e1a8, 32) \
    X(B, obstacleTypes,                    0x0e1c8, 32) \
    X(B, trackFeatureData,                 0x0e1e8, 32) \
    X(B, lapMinutes,                       0x0e208, 24) /* playerStatsArray */ \
    X(B, lapSeconds,                       0x0e220, 24) /* lapTimeSeconds */ \
    X(B, lapHundredths,                    0x0e238, 24) /* lapTimeSubseconds */ \
    X(B, segmentVisibilityData,            0x0e252, 100) \
    X(B, playerHolePositions,              0x0e336, 12) \
    X(B, playerNames,                      0x105ab, 192) \
    X(B, lapRecordName,                    0x50548, 12) /* in menuTextStrings */ \
    X(B, raceRecordName,                   0x50555, 12) /* in menuTextStrings */

#define STATE_1(name)   int name;
#define STATE_2(name)   int name[2];
#define STATE_3(name)   int name[3];
#define STATE_4(name)   int name[4];
#define STATE_12(name)  int name[12];
#define STATE_16(name)  int name[16];
#define STATE_24(name)  int name[24];
#define STATE_32(name)  int name[32];
#define STATE_36(name)  int name[36];
#define STATE_100(name) int name[100];
#define STATE_122(name) int name[122];
#define STATE_128(name) int name[128];
#define STATE_144(name) int name[144];
#define STATE_192(name) int name[192];
#define STATE_256(name) int name[256];
#define STATE_FIELD(kind, name, offset, count) STATE_##count(name)

enum { LEFT, RIGHT, LEFT_GROUND, RIGHT_GROUND, LEFT_POST, RIGHT_POST, CROSS, LINES };

/* The road from one cross-section to the next; the posts and CROSS are at its far end. */
typedef struct {
    uint32_t line[LINES];               /* see scene.h */
    uint8_t  segment, colour, flags, steering;
} road_section;

/* The bottom of each part of a shape, with the sides that go up from it. */
typedef struct {
    int y;                              /* negative when used */
    int left, right;                    /* right comes just before left in the ring */
} bottom;

#define FIRST_PREVIEW_SECTION 3         /* minimumRenderQueueOffset / 32 */
#define MAX_SECTIONS   52               /* renderCommandQueue */
#define LAST_SECTION   47               /* stop adding here */
#define OPPONENT_LINES 36
#define LINE_WORDS     5000             /* no new lines after this many, as in the original */
#define FAR_WORDS      600
#define RING_SIZE      128

/* The slopes of the drawbridge, which moves, in the original's data. */
#define DRAWBRIDGE_HEIGHTS 0x11085
#define DRAWBRIDGE_BYTES   0x48

typedef struct {
    STATE(STATE_FIELD)
    random_state random;                /* offset 0x53ea2 */
    int          infinite_boost;        /* set by the front end */
    uint32_t    *screen[2];             /* set by the host: two pictures, or one twice */
    int          square_x, square_z;    /* the segment's square, relative to the car's */

    /* What scene.c finds for paint.c to draw. */
    int          section_count;         /* renderCommandQueueOffset / 32 */
    int          far_section;           /* farSegmentQueueOffset / 32 */
    int          opponent_section;      /* opponentSegmentQueueOffset / 32, or -1 */
    int          line_end;              /* the words used in line_buffer */
    int          far_end;               /* and in far_points */

    /* Only for use inside scene.c. */
    struct {
        int is_preview;                 /* segmentConfigLoadedFlag */
        int depth;                      /* perspectiveDepthDivisor */
        int near_height[2];             /* lbW00D434: the cross-section behind the car */
        int last_point;                 /* lbB056DC0 */
        int opponent_point;             /* previousSegmentOffset / 2, or 0x7f */
        int xo, yo;                     /* quadTranslateX and Y, the middle of an axle */
        int across_x, across_y;         /* viewOffsetX and Y, half an axle */
        int up_x, up_y;                 /* viewStepX and Y, at right angles to it */
    } scene;

    /* Only for use inside paint.c. */
    struct {
        uint32_t *view;                 /* viewportTopAddress */
        uint32_t  colour;               /* in all pixels of a word */
        int       is_car;               /* trackRenderingEnableFlag */
        int       trim, side;           /* trackColorIndex1 and 2 */
        int       is_plain;             /* segmentRenderingFlag: sides in the trim's colour */
        int       section;              /* renderCommandQueueOffset / 32 */
        int       current;              /* currentSegmentQueueOffset / 32 */
        int       barrier;              /* barrierSegmentQueueOffset / 32 */
        int       ring_start, ring_end;
        int       bottom_count;
        uint32_t  ring[RING_SIZE];      /* edgeSortBuffer */
        bottom    bottoms[RING_SIZE];   /* renderDataBuffer */
        struct {
            int            y, left, right;
            const int16_t *right_x;
        } waiting[RING_SIZE];
    } paint;

    uint32_t     opponent_lines[OPPONENT_LINES];
    road_section sections[MAX_SECTIONS];
    int16_t      line_buffer[LINE_WORDS + 1500];        /* lines may run past the limit */

    /* The road in the distance, made by build_far_points(). */
    int16_t      far_points[FAR_WORDS]; /* segmentGeometryData */
    int          far_start[100];        /* segmentDataPointers, as places in far_points */
    uint8_t      render_depth[100];     /* segmentRenderDepthTable */

    /* The original's index can go past the slopes, so keep what follows them too. */
    uint8_t      drawbridge[DRAWBRIDGE_BYTES + 0x100];
} game_state;

extern const uint8_t *game_data;        /* the original program's data */

#define W(x)       ((int16_t) (x))
#define HIGH(x)    ((x) >> 8 & 0xff)
#define LOW(x)     ((x) & 0xff)
#define NEGATIVE(byte) ((byte) & 0x80)

enum { X, Y, Z };

static inline int absolute(int v)
{
    return v < 0 ? W(-v) : v;
}

/* Signed 1.15 multiply. */
static inline int scale(int a, int b)
{
    return W(a * b >> 15);
}

/* Supplied by the host: 2 is a car collision, 3 an impact, 4 a creak, 5 a hole. */
void play_sample(game_state *g, int number);

#endif
