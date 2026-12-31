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

#define DRAWBRIDGE_TRACK    5
#define DRAWBRIDGE_FIRST    0x33        /* its segments */
#define DRAWBRIDGE_LAST     0x37
#define DRAWBRIDGE_APPROACH 0x30
#define DRAWBRIDGE_PERIOD   0xc0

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

/* The heights in a segment. Those of the drawbridge change, so each game has its own. */
static const uint8_t *heights(game_state *g, int offset)
{
    const uint8_t *p;
    int            place;

    p = geometry(offset);
    place = p - (game_data + DRAWBRIDGE_HEIGHTS);
    return (unsigned) place < DRAWBRIDGE_BYTES ? g->drawbridge + place : p;
}

/* loadTrackSegmentConfiguration */
void load_segment_configuration(game_state *g, int segment)
{
    const uint8_t *p;
    int            index, properties;

    index = g->segmentGeometryIndices[segment];
    g->geometryFormatFlag = index;
    g->primaryGeometryOffset = geometry_offset(index);
    index = g->segmentAlternateGeometryIndices[segment];
    g->segmentAlternateFlag = index >> 7 << 1;
    g->alternateGeometryOffset = geometry_offset(index);
    g->segmentBezierOffset1 = g->segmentInterpolationPoint1[segment];
    g->segmentBezierOffset2 = g->segmentInterpolationPoint2[segment];

    properties = g->trackSegmentPropertiesTable[segment];
    g->segmentSlopeFlags = properties & 0xc0;
    g->reverseDirectionFlag = (properties & 0x10) << 3;
    g->trackGeometryTypeIndex = properties & 0x0f;
    p = game_data + TRACK_GEOMETRY + g->trackGeometryTypeIndex * 2;
    g->geometryDatabaseOffset = p[0] << 8 | p[1];
    p = geometry(g->geometryDatabaseOffset);
    g->segmentSteeringFlags = p[1];
    p += p[0];
    g->trackSegmentLimit = p[0];
    g->trackSegmentLimitDoubled = LOW(p[0] << 1);
    g->maxSegmentIndex = LOW(p[0] - 2);
    g->maxSegmentIndexDoubled = LOW(g->maxSegmentIndex << 1);
    g->trackModeParameter = LOW((p[0] >> 1) - 1);
    g->trackDirectionInversionFlag = (p[1] & 1) << 7;
    g->segmentOrientationPrimary = p[2];
    g->segmentOrientationAlternate = p[3];
    g->segmentBaseSteeringOffset = p[6];
}

/* advanceToNextSegment */
void advance_segment(game_state *g)
{
    if (++g->currentSegmentIndex >= g->numTrackSegments) g->currentSegmentIndex = 0;
}

/* retreatToPreviousSegment */
void retreat_segment(game_state *g)
{
    if (--g->currentSegmentIndex < 0) g->currentSegmentIndex = g->numTrackSegments - 1;
}

/* A height as stored: even points are on one edge of the road, odd on the other. */
int raw_point(game_state *g, int index)
{
    const uint8_t *p;
    int            v;

    p = heights(g, index & 1 ? g->alternateGeometryOffset : g->primaryGeometryOffset);
    if (NEGATIVE(g->geometryFormatFlag)) {
        p += index & 0xfe;
        return (p[0] & 0x7f) << 8 | p[1];
    }
    v = p[index >> 1];
    return (v << 1 & 0xe0) | (v & 0x0f) << 8;
}

/* Whether the track marks a cross-section, to be drawn at any distance. */
int segment_point_is_kept(game_state *g, int number)
{
    const uint8_t *p;

    p = heights(g, g->primaryGeometryOffset);
    return NEGATIVE(p[NEGATIVE(g->geometryFormatFlag) ? number * 2 : number]);
}

/* getTrackDataPoint */
int track_point(game_state *g, int index)
{
    return W(raw_point(g, index) + (index & 1 ? g->segmentBezierOffset2 : g->segmentBezierOffset1)) >> 5;
}

void init_game(game_state *g)
{
    int i;

    *g = (game_state) { 0 };
    for (i = 0; i < (int) sizeof(g->drawbridge); i++) g->drawbridge[i] = game_data[DRAWBRIDGE_HEIGHTS + i];
}

/* initializeSegmentFlags */
void clear_segment_flags(game_state *g)
{
    int i;

    for (i = 0; i < 32; i++) {
        g->trackSegmentData[60 + i] = -0x8000;
        g->segmentProcessedFlags[i * 2] = 0x80;
    }
}

/* ---- Loading a track ---- */

/* initializeLookupTables: which segment is on each square of the map. */
void build_segment_grid(game_state *g)
{
    int i;

    for (i = 0; i < 256; i++) g->trackSegmentGrid[i] = 0xff;
    for (i = 0; i < g->numTrackSegments; i++) g->trackSegmentGrid[g->trackSegmentCoordinates[i]] = i;
}

/* initializeTrackDifficultyParameters. The super league has its own values. */
static void set_difficulty(game_state *g)
{
    const uint8_t *p;
    int            i;

    if (g->additionalPlayerCount && g->currentRaceNumber) return;
    for (i = 0; i < 256; i++) next_random(&g->random);
    p = game_data + DIFFICULTY + g->currentTrackID + (g->currentPlayerContext ? 0x20 : 0);
    g->damageFrameLimit = g->trackMetadataBuffer[g->currentPlayerContext ? 1 : 0];
    g->aiLookAheadDistance = LOW((next_random(&g->random) & p[0]) + p[8]);
    g->aiCorneringSkill = LOW((next_random(&g->random) & p[16]) + p[24]);
}

/*
 * How fast the opponent may go on each segment. Working backwards, the limit
 * rises by 10 a segment from each bend or obstacle. Bit 7 marks an obstacle
 * and the three segments before it.
 */
static void set_opponent_limits(game_state *g)
{
    int segment, obstacle, limit, v, marked;

    limit = 0x7c;
    marked = 0;
    for (segment = g->numTrackSegments - 1; segment >= 0; segment--) {
        for (obstacle = g->obstacleCount - 1; obstacle >= 0; obstacle--)
            if (g->obstacleSegmentIndices[obstacle] == segment) break;
        if (obstacle >= 0) {
            v = g->obstacleTypes[obstacle];
            if (NEGATIVE(v)) marked = 3;
            limit = v & 0x7f;
        } else {
            if (NEGATIVE(game_data[GEOMETRY_TYPES + (g->trackSegmentPropertiesTable[segment] & 0x0f)])) {
                limit = LOW(g->aiCorneringSkill - 10);
                v = g->aiCorneringSkill;
            } else {
                if (!NEGATIVE(limit + 10)) limit = LOW(limit + 10);
                v = limit;
            }
            if (marked) {
                marked--;
                v |= 0x80;
            }
        }
        g->segmentVisibilityData[segment] = v;
    }
}

/* processTrackDataBuffer: unpack a track, chosen by currentTrackID. */
void load_track(game_state *g)
{
    static const int8_t step[4] = { 0x10, 1, -0x10, -1 };       /* map squares are $zx */
    const uint8_t      *p, *special;
    int                 height[2], segment, packed, previous, repeat, square, side, type, alternate, last;

    p = game_data + TRACK_OFFSETS + g->currentTrackID * 2;
    p = geometry(p[0] << 8 | p[1]);
    g->numTrackSegments = *p++;
    g->playerSpawnSegment = *p++;
    g->lapApproachSegment = *p++;
    g->finishLineSegmentIndex = *p++;
    height[0] = height[1] = W(p[1] << 8 | p[0]);
    p += 2;

    g->segmentAlternateFlag = 0;
    g->segmentProgressDistance = 0;
    previous = repeat = square = 0;
    for (segment = 0; segment < g->numTrackSegments; segment++) {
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
        g->trackSegmentCoordinates[segment] = square;
        type = packed & 0x0f;
        if (type >= 0x0c) {
            special = game_data + SPECIAL_SEGMENTS + type - 0x0c;
            g->trackSegmentPropertiesTable[segment] = previous & 0xf0;
            g->segmentGeometryIndices[segment] = special[0];
            alternate = special[2];
        } else {
            g->trackSegmentPropertiesTable[segment] = previous;
            g->segmentGeometryIndices[segment] = alternate = *p++;
            if (!(packed & 0x20)) alternate = *p++;
        }
        g->segmentAlternateGeometryIndices[segment] = (alternate & 0x7f) | g->segmentAlternateFlag << 6;
        g->segmentWorldPositions[segment] = W(g->segmentProgressDistance << 5);

        load_segment_configuration(g, segment);
        g->segmentAlternateFlag = (g->segmentAlternateFlag + g->maxSegmentIndex) & 2;
        g->segmentProgressDistance = (g->segmentProgressDistance + g->trackModeParameter) & 0xffff;

        /* Each segment starts at the height where the last one ended. */
        for (side = 0; side < 2; side++) {
            last = g->trackModeParameter * 2 + side;
            height[side] = W(height[side] - raw_point(g, side));
            (side ? g->segmentInterpolationPoint2 : g->segmentInterpolationPoint1)[segment] = height[side];
            height[side] = W(height[side] + raw_point(g, last));
        }
    }
    g->primaryGeometryOffset = g->alternateGeometryOffset;        /* as the original leaves it */

    g->lapLineSegment = g->lapApproachSegment + 1 < g->numTrackSegments ? g->lapApproachSegment + 1 : 0;
    g->startWorldPosition = W(g->segmentProgressDistance << 5);
    for (segment = 0; segment < 4; segment++) g->trackMetadataBuffer[segment] = *p++;
    g->obstacleCount = *p++;
    g->trackFeatureCount = *p++;
    for (segment = 0; segment < g->obstacleCount; segment++) {
        g->obstacleSegmentIndices[segment] = *p++;
        g->obstacleTypes[segment] = *p++;
    }
    for (segment = 0; segment < g->trackFeatureCount; segment++) g->trackFeatureData[segment] = *p++;
    set_difficulty(g);
    set_opponent_limits(g);
}

/* ---- The drawbridge ---- */

static int on_drawbridge(int segment)
{
    return segment >= DRAWBRIDGE_FIRST && segment <= DRAWBRIDGE_LAST;
}

static void set_far_heights(game_state *g, const uint8_t places[4], int height)
{
    int i;

    for (i = 0; i < 4; i++) g->far_points[g->far_start[DRAWBRIDGE_FIRST] + places[i]] = height;
}

/*
 * animateDrawBridge: raise and lower it while no car is near. Each half is a
 * straight slope, and the two are mirror images. Returns 1 if it moved.
 */
int animate_drawbridge(game_state *g)
{
    static const uint8_t near[4] = { 3, 6, 38, 41 }, middle[4] = { 10, 13, 31, 34 };
    uint8_t *p;
    int      phase, step, height, from;

    if (g->currentTrackID != DRAWBRIDGE_TRACK) return 0;
    if (on_drawbridge(g->playerSegmentIndex) || on_drawbridge(g->opponentSegmentIndex)
        || (g->drawBridgeActive && g->opponentSegmentIndex >= DRAWBRIDGE_APPROACH
                && g->opponentSegmentIndex <= DRAWBRIDGE_LAST)) {
        g->drawBridgeActive = 0x0c;
        return 0;
    }
    g->drawBridgeActive = 0;
    phase = LOW(g->drawBridgeAnimationPhase + g->framesSinceCopperlistUpdate);
    if (phase >= DRAWBRIDGE_PERIOD) phase = 0;
    g->drawBridgeAnimationPhase = phase;
    phase -= DRAWBRIDGE_PERIOD / 2;
    if (phase < 0) phase = ~phase;

    step = phase * 5 + 0x80;
    height = 0;
    p = g->drawbridge;
    for (from = 2; from <= 0x20; from += 2) {
        if (from != 0x12) height += step;       /* where two segments meet, both have the point */
        p[from] = p[0x46 - from] = height >> 8 | (from == 0x20 ? 0x80 : 0);
        p[from + 1] = p[0x47 - from] = LOW(height);
    }
    g->segmentProgressDistance = height;
    if (g->drawBridgeUpdateFlag) {
        /* The original takes one byte from the wrong place. */
        height = W(((p[0x10] << 8 | p[0x13]) & 0x7fff) + g->segmentInterpolationPoint1[DRAWBRIDGE_FIRST]);
        set_far_heights(g, near, height);
        height = W(((p[0x20] << 8 | p[0x21]) & 0x7fff) + g->segmentInterpolationPoint1[DRAWBRIDGE_FIRST + 1]);
        set_far_heights(g, middle, height);
    }
    g->drawBridgeUpdateFlag = 0x80;
    return 1;
}
