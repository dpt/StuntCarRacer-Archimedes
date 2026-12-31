/*
 * Track data: loading a track and reading its segments. Comments give the
 * original names where they differ.
 */
#include "state.h"
#include "track.h"

/* Offsets in the game data. */
#define DIFFICULTY       0x1172c        /* lbW01172C */
#define TRACK_GEOMETRY   0x10882
#define GEOMETRY_OFFSETS 0x108a2
#define TRACK_OFFSETS    0x109a2
#define SPECIAL_SEGMENTS 0x4cbc4

game_state     g;
const uint8_t *game_data;

static int geometry_offset(int index)
{
    const uint8_t *p;

    p = game_data + GEOMETRY_OFFSETS + (index & 0x7f) * 2;
    return p[0] << 8 | p[1];
}

/* Offsets in the track data are little-endian and relative to $B100. */
const uint8_t *geometry(int offset)
{
    return game_data + TRACK_GEOMETRY + (((LOW(offset) << 8 | offset >> 8) - 0xb100) & 0xffff);
}

/* loadTrackSegmentConfiguration */
void load_segment_configuration(int segment)
{
    const uint8_t *p;
    int            index, properties;

    index = g.segmentGeometryIndices[segment];
    g.geometryFormatFlag = index;
    g.primaryGeometryOffset = geometry_offset(index);
    index = g.segmentAlternateGeometryIndices[segment];
    g.segmentAlternateFlag = index >> 7 << 1;
    g.alternateGeometryOffset = geometry_offset(index);
    g.segmentBezierOffset1 = g.segmentInterpolationPoint1[segment];
    g.segmentBezierOffset2 = g.segmentInterpolationPoint2[segment];

    properties = g.trackSegmentPropertiesTable[segment];
    g.segmentSlopeFlags = properties & 0xc0;
    g.reverseDirectionFlag = (properties & 0x10) << 3;
    g.trackGeometryTypeIndex = properties & 0x0f;
    p = game_data + TRACK_GEOMETRY + g.trackGeometryTypeIndex * 2;
    g.geometryDatabaseOffset = p[0] << 8 | p[1];
    p = geometry(g.geometryDatabaseOffset);
    g.segmentSteeringFlags = p[1];
    p += p[0];
    g.trackSegmentLimit = p[0];
    g.trackSegmentLimitDoubled = LOW(p[0] << 1);
    g.maxSegmentIndex = LOW(p[0] - 2);
    g.maxSegmentIndexDoubled = LOW(g.maxSegmentIndex << 1);
    g.trackModeParameter = LOW((p[0] >> 1) - 1);
    g.trackDirectionInversionFlag = (p[1] & 1) << 7;
    g.segmentOrientationPrimary = p[2];
    g.segmentOrientationAlternate = p[3];
    g.segmentBaseSteeringOffset = p[6];
}

/* advanceToNextSegment */
void advance_segment(void)
{
    if (++g.currentSegmentIndex >= g.numTrackSegments) g.currentSegmentIndex = 0;
}

/* retreatToPreviousSegment */
void retreat_segment(void)
{
    if (--g.currentSegmentIndex < 0) g.currentSegmentIndex = g.numTrackSegments - 1;
}

/* A height as stored: even points are on one edge of the road, odd on the other. */
static int raw_point(int index)
{
    const uint8_t *p;
    int            v;

    p = geometry(index & 1 ? g.alternateGeometryOffset : g.primaryGeometryOffset);
    if (NEGATIVE(g.geometryFormatFlag)) {
        p += index & 0xfe;
        return (p[0] & 0x7f) << 8 | p[1];
    }
    v = p[index >> 1];
    return (v << 1 & 0xe0) | (v & 0x0f) << 8;
}

/* getTrackDataPoint */
int track_point(int index)
{
    return W(raw_point(index) + (index & 1 ? g.segmentBezierOffset2 : g.segmentBezierOffset1)) >> 5;
}

/* ---- Loading a track ---- */

/* initializeLookupTables: which segment is on each square of the map. */
void build_segment_grid(void)
{
    int i;

    for (i = 0; i < 256; i++) g.trackSegmentGrid[i] = 0xff;
    for (i = 0; i < g.numTrackSegments; i++) g.trackSegmentGrid[g.trackSegmentCoordinates[i]] = i;
}

/* initializeTrackDifficultyParameters. The super league has its own values. */
static void set_difficulty(void)
{
    const uint8_t *p;
    int            i;

    if (g.additionalPlayerCount && g.currentRaceNumber) return;
    for (i = 0; i < 256; i++) next_random(&g.random);
    p = game_data + DIFFICULTY + g.currentTrackID + (g.currentPlayerContext ? 0x20 : 0);
    g.damageFrameLimit = g.trackMetadataBuffer[g.currentPlayerContext ? 1 : 0];
    g.aiLookAheadDistance = LOW((next_random(&g.random) & p[0]) + p[8]);
    g.aiCorneringSkill = LOW((next_random(&g.random) & p[16]) + p[24]);
}

/*
 * How fast the opponent may go on each segment. Working backwards, the limit
 * rises by 10 a segment from each bend or obstacle. Bit 7 marks an obstacle
 * and the three segments before it.
 */
static void set_opponent_limits(void)
{
    int segment, obstacle, limit, v, marked;

    limit = 0x7c;
    marked = 0;
    for (segment = g.numTrackSegments - 1; segment >= 0; segment--) {
        for (obstacle = g.obstacleCount - 1; obstacle >= 0; obstacle--)
            if (g.obstacleSegmentIndices[obstacle] == segment) break;
        if (obstacle >= 0) {
            v = g.obstacleTypes[obstacle];
            if (NEGATIVE(v)) marked = 3;
            limit = v & 0x7f;
        } else {
            if (NEGATIVE(game_data[GEOMETRY_TYPES + (g.trackSegmentPropertiesTable[segment] & 0x0f)])) {
                limit = LOW(g.aiCorneringSkill - 10);
                v = g.aiCorneringSkill;
            } else {
                if (!NEGATIVE(limit + 10)) limit = LOW(limit + 10);
                v = limit;
            }
            if (marked) {
                marked--;
                v |= 0x80;
            }
        }
        g.segmentVisibilityData[segment] = v;
    }
}

/* processTrackDataBuffer: unpack a track, chosen by currentTrackID. */
void load_track(void)
{
    static const int8_t step[4] = { 0x10, 1, -0x10, -1 };       /* map squares are $zx */
    const uint8_t      *p, *special;
    int                 height[2], segment, packed, previous, repeat, square, side, type, alternate, last;

    p = game_data + TRACK_OFFSETS + g.currentTrackID * 2;
    p = geometry(p[0] << 8 | p[1]);
    g.numTrackSegments = *p++;
    g.playerSpawnSegment = *p++;
    g.lapApproachSegment = *p++;
    g.finishLineSegmentIndex = *p++;
    height[0] = height[1] = W(p[1] << 8 | p[0]);
    p += 2;

    g.segmentAlternateFlag = 0;
    g.segmentProgressDistance = 0;
    previous = repeat = square = 0;
    for (segment = 0; segment < g.numTrackSegments; segment++) {
        /* A low nibble of 15 repeats the segment before it. */
        while (!repeat && (*p & 0x0f) == 0x0f) repeat = *p++ >> 4;
        if (repeat) {
            repeat--;
            packed = previous;
            if (packed & 0x10) packed ^= 0xc0;
            square = LOW(square + step[packed >> 6]);
        } else {
            packed = previous = *p++;
            square = *p++;
        }
        g.trackSegmentCoordinates[segment] = square;
        type = packed & 0x0f;
        if (type >= 0x0c) {
            special = game_data + SPECIAL_SEGMENTS + type - 0x0c;
            g.trackSegmentPropertiesTable[segment] = previous & 0xf0;
            g.segmentGeometryIndices[segment] = special[0];
            alternate = special[2];
        } else {
            g.trackSegmentPropertiesTable[segment] = previous;
            g.segmentGeometryIndices[segment] = alternate = *p++;
            if (!(packed & 0x20)) alternate = *p++;
        }
        g.segmentAlternateGeometryIndices[segment] = (alternate & 0x7f) | g.segmentAlternateFlag << 6;
        g.segmentWorldPositions[segment] = W(g.segmentProgressDistance << 5);

        load_segment_configuration(segment);
        g.segmentAlternateFlag = (g.segmentAlternateFlag + g.maxSegmentIndex) & 2;
        g.segmentProgressDistance = (g.segmentProgressDistance + g.trackModeParameter) & 0xffff;

        /* Each segment starts at the height where the last one ended. */
        for (side = 0; side < 2; side++) {
            last = g.trackModeParameter * 2 + side;
            height[side] = W(height[side] - raw_point(side));
            (side ? g.segmentInterpolationPoint2 : g.segmentInterpolationPoint1)[segment] = height[side];
            height[side] = W(height[side] + raw_point(last));
        }
    }
    g.primaryGeometryOffset = g.alternateGeometryOffset;        /* as the original leaves it */

    g.lapLineSegment = g.lapApproachSegment + 1 < g.numTrackSegments ? g.lapApproachSegment + 1 : 0;
    g.startWorldPosition = W(g.segmentProgressDistance << 5);
    for (segment = 0; segment < 4; segment++) g.trackMetadataBuffer[segment] = *p++;
    g.obstacleCount = *p++;
    g.trackFeatureCount = *p++;
    for (segment = 0; segment < g.obstacleCount; segment++) {
        g.obstacleSegmentIndices[segment] = *p++;
        g.obstacleTypes[segment] = *p++;
    }
    for (segment = 0; segment < g.trackFeatureCount; segment++) g.trackFeatureData[segment] = *p++;
    set_difficulty();
    set_opponent_limits();
}
