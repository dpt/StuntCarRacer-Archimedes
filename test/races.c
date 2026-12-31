/*
 * Run the port's routines beside the original in recorded races.
 *
 * Usage: test-races SCRIPT|MEMORY.mem...
 *
 * Each time the original enters one of the routines in cases[], the C version
 * starts from the same memory. When the original returns, all of the game's
 * memory must match, apart from the scratch variables listed below.
 *
 * A .mem file, saved by build/ref in a race, is a starting point for steps
 * with random changes. These reach code that the races do not.
 */
#ifndef STEPS
#define STEPS 20000             /* random steps for each .mem file */
#endif
#include "oracle.h"
#include "compare.h"
#include "../src/cockpit.h"
#include "../src/display.h"
#include "../src/input.h"
#include "../src/opponent.h"
#include "../src/paint.h"
#include "../src/physics.h"
#include "../src/picture.h"
#include "../src/position.h"
#include "../src/race.h"
#include "../src/scene.h"
#include "../src/track.h"

#define FAR_END      0x57a02        /* segmentDataWritePointer */
#define QUEUE_OFFSET 0x59a48        /* renderCommandQueueOffset */
/* Variables that later code never reads before writing. */
static const struct { uint32_t offset, size; const char *name; } scratch[] = {
    { 0x00c50, 16, "audioChannelMasks, cleared by playSample" },
    { 0x0d418, 4, "tempByte1 to 4" },
    { 0x0d412, 2, "trackDistance" },
    { 0x0d42a, 4, "perpendicularOffsetY, tempAttenuatedValue" },
    { 0x0d440, 1, "trackDirection" },
    { 0x0d443, 1, "distanceCharacteristic" },
    { 0x0d44a, 1, "collisionDistanceTemp" },
    { 0x0d46d, 2, "textHorizontalOffset, textYOffset" },
    { 0x0d48c, 1, "unusedDisplayFlag2" },
    { 0x0d491, 1, "trackOffsetBase" },
    { 0x0d4c5, 1, "segmentDataStartIndex" },
    { 0x0d4bb, 1, "trackSideIndicatorCopy" },
    { 0x0d4c9, 1, "globalFrameCounter, for the serial link" },
    { 0x0d4d5, 2, "gridLookupX, gridLookupY" },
    { 0x0d4de, 1, "unusedDisplayFlag1" },
    { 0x0d4e2, 1, "gameModeStateFlags, for the serial link" },
    { 0x0d4e4, 1, "tempByte5" },
    { 0x0d4e6, 1, "segmentHalfFlags" },
    { 0x0d4f6, 2, "tempWord1" },
    { 0x0d4f8, 1, "tempWord2" },
    { 0x0d4f9, 1, "wheelDataOffset" },
    { 0x0d502, 12, "splineControlPoint1 to 4, additionalInterpolationPoints" },
    { 0x0d51c, 2, "lbW00D51C" },
    { 0x0d536, 2, "perspectiveDepthDivisor" },
    { 0x0d54c, 1, "adjustedDistanceValue, above lateralTrackPosition" },
    { 0x0d5cc, 4, "rotatedCameraX" },
    { 0x0d5d4, 4, "rotatedCameraZ" },
    { 0x0d66c, 2, "a fourth wheel of the opponent, set by initializeTrackCoordinates" },
    { 0x4956b, 3, "the player's lap time, for the serial link" },
    { 0x4be4e, 2, "interpolationBlendFactor" },
    { 0x577c0, 4, "transformedGridX and transformedGridY" },
    { 0x57bab, 1, "damageBarColor" },
    { 0x0d434, 4, "lbW00D434 and lbW00D436, locals in scene.c" },
    { 0x0d45c, 1, "lbB00D45C" },
    { 0x0d467, 1, "previousSegmentOffset" },
    { 0x0d47a, 1, "segmentProcessingIndex" },
    { 0x0d47c, 1, "previousSegmentOffset" },
    { 0x0d47f, 1, "lbB00D47F" },
    { 0x0d4ad, 2, "lbB00D4AD and lbB00D4AE" },
    { 0x0d4e8, 1, "renderingIndex" },
    { 0x0d512, 2, "opponentSegmentQueueOffset, compared as opponent_section" },
    { 0x0d514, 4, "processedSegmentIndices1" },
    { 0x0d5c0, 2, "rawTrackDataOffset" },
    { 0x56dc0, 1, "lbB056DC0" },
    { 0x57770, 80, "segmentRenderDepthTable, compared as render_depth" },
    { 0x579fa, 2, "lbB0579FA" },
    { 0x579fc, 4, "lbW0579FC and lbW0579FE" },
    { 0x57a00, 2, "segmentRenderFlags" },
    { 0x57a02, 4, "segmentDataWritePointer" },
    { 0x581a2, 6, "lbW0581A2" },
    { 0x59a44, 4, "lineDrawingBufferPointer" },
    { 0x59a48, 4, "renderCommandQueueOffset" },
    { 0x5ac2c, 2, "farSegmentQueueOffset" },
    { 0x5b3d8, 1, "segmentAlternateRenderFlag" },
    { 0x5b3da, 1, "segmentProcessedFlag" },
    { FAR_END, 4, "segmentDataWritePointer, compared as far_end" },
    { QUEUE_OFFSET, 2, "renderCommandQueueOffset, compared as section_count" },
    { 0x00c60, 1, "grindSampleID" },
    { 0x0d461, 1, "segmentPropertyFlags" },
    { 0x0d448, 1, "segmentRepeatCounter" },
    { 0x0d490, 1, "renderModeFlag" },
    { 0x0d4d7, 1, "collisionImpactLevel" },
    { 0x4b12e, 20, "text colours and position" },
    { 0x57d75, 1, "lbB057D75" },
    { 0x5b841, 1, "spriteUpdatePendingFlag" },
    { 0x5ba66, 6, "renderGraphicsCurrentX and Y" },
    { 0x5ba6c, 10, "the wheels, in graphicsRenderingParameters, but not their heights" },
    { 0x5ba78, 46, "the same" },
    { 0x5baa8, 36, "the same" },
    { 0x5bcbc, 0xc0, "the wheels' sprites, in graphicsRenderingParameters" },
    { 0x5bba6, 0x40, "where to draw the chains, in graphicsRenderingParameters" },
    { 0x5bbe4, 0x32, "where to draw the holes, in graphicsRenderingParameters" },
};

/* The number is D1 on entry. */
static void run_physics(int d1) { (void) d1; update_game_physics(g); }
static void run_camera(int d1)  { (void) d1; calculate_camera_transform(g); }
static void run_locate(int d1)  { (void) d1; update_opponent(g, locate_player(g)); }
static void run_opponent(int d1) { (void) d1; place_opponent(g); }
static void run_player(int d1)  { place_player(g, d1); }
static void run_grid(int d1)    { (void) d1; build_segment_grid(g); }
static void run_input(int d1)   { (void) d1; process_player_input(g); }
static void run_pitch(int d1)   { (void) d1; update_engine_pitch(g); }
static void run_damage(int d1)  { (void) d1; update_damage(g); }
static void run_timers(int d1)  { (void) d1; update_timers(g); }

static void run_bridge(int d1)  { (void) d1; animate_drawbridge(g); }

/* The original also clears bytes that the port does not have. */
static uint8_t  before[GAME_SIZE];
static void run_setup(int d1)
{
    const uint8_t *p;

    (void) d1;
    prepare_race(g);
    p = before + 0x1176c + before[0x0e2d0];
    memset(before + 0x0d3f8, 0, 0x0d6d0 - 0x0d3f8);
    memcpy(before + 0x0d3f8, p, 11);
    memset(before + 0x003d6, 0, 128);       /* the keyboard */
}

/*
 * The road in the distance and the lines are not in the game's data area but in
 * buffers of their own. The C version starts from the original's far points.
 */
static uint32_t far_data, far_pointers, line_data, queue_data;
static int      had_near_lines;

static int far_place(int segment)
{
    return (be32(mem + far_pointers + segment * 4) - far_data) / 2;
}

static void load_far_points(void)
{
    int i;

    for (i = 0; i < FAR_WORDS; i++) g->far_points[i] = get(mem + far_data + i * 2, 2, 1);
    for (i = 0; i < 80; i++) g->far_start[i] = far_place(i);
    g->far_end = (be32(mem + game_base + FAR_END) - far_data) / 2;
    memcpy(g->render_depth, mem + game_base + 0x57770, sizeof(g->render_depth));
}

static void run_far(int d1)     { (void) d1; build_far_points(g); }

static void run_render(int d1)
{
    (void) d1;
    had_near_lines = g->renderingLoopIndex != 0;
    build_scene(g);
}

/* The view, in which the original has a bit of each pixel in each of four planes. */
static uint32_t view[VIEW_HEIGHT * ROW_WORDS], view_data;

static uint32_t eight_pixels(const uint8_t *p)
{
    static uint32_t spread[256];
    int             i, k;

    if (!spread[1])
        for (i = 0; i < 256; i++)
            for (k = 0; k < 8; k++) if (i & 0x80 >> k) spread[i] |= 1u << k * 4;
    return spread[p[0]] | spread[p[8000]] << 1 | spread[p[16000]] << 2 | spread[p[24000]] << 3;
}

static void run_paint(int d1)
{
    int x, y;

    (void) d1;
    view_data = be32(mem + game_base + 0x5be90);        /* viewportTopAddress */
    for (y = 0; y < VIEW_HEIGHT; y++)
        for (x = 0; x < VIEW_WIDTH / 8; x++) view[y * ROW_WORDS + x] = eight_pixels(mem + view_data + y * 40 + x);
    paint_scene(g, view);
}

/* The screen, starting as the original's fastRenderBuffer. */
static uint32_t screen[PICTURE_HEIGHT * ROW_WORDS], screen_data;

static void run_cockpit(int d1)
{
    int i;

    (void) d1;
    for (i = 0; i < PICTURE_HEIGHT * ROW_WORDS; i++) screen[i] = eight_pixels(mem + screen_data + i);
    draw_cockpit(g, screen);
}

static void run_wheels(int d1)  { (void) d1; turn_wheels(g); }

static int answer;              /* of the parts of the main loop that decide */
static void run_over(int d1)    { (void) d1; answer = race_over(g); }
static void run_replace(int d1) { (void) d1; answer = car_needs_replacing(g); }

enum { PHYSICS, CAMERA, LOCATE, PLACE, GRID, INPUT, PITCH, OPPONENT, DAMAGE, TIMERS, OVER, REPLACE, SETUP, BRIDGE, DISTANCE, RENDER, PAINT, COCKPIT, WHEELS, CASES };
static struct {
    const char *name;
    int         skip;           /* bytes of the routine to leave out */
    void      (*run)(int d1);
    uint32_t    entry;
    int         calls;
} cases[CASES] = {
    { "updateGamePhysics", 0, run_physics, 0, 0 },
    { "calculateCameraTransform", 0, run_camera, 0, 0 },
    { "processGameFrame", 6, run_locate, 0, 0 },        /* after prepareFrameRendering */
    { "initializePlayerAtSegment", 0, run_player, 0, 0 },
    { "initializeLookupTables", 0, run_grid, 0, 0 },
    { "processPlayerInput", 6, run_input, 0, 0 },       /* after readControllerInput */
    { "updateEngineAudioPitch", 0, run_pitch, 0, 0 },
    { "initializeTrackCoordinates", 0, run_opponent, 0, 0 },
    { "updateDamageAndTimers", 0, run_damage, 0, 0 },
    { "updateFrameThrottlingAndTimers", 0, run_timers, 0, 0 },
    { "checkGameEndConditions", -46, run_over, 0, 0 },
    { "continueGameLoop", 12, run_replace, 0, 0 },      /* after handlePause */
    { "loadPlayerConfiguration", 0, run_setup, 0, 0 },
    { "animateDrawBridge", 0, run_bridge, 0, 0 },
    { "generateTrackSegmentData", 0, run_far, 0, 0 },
    { "processGameFrame.setupRendering", 0, run_render, 0, 0 },
    { "lbC0569AE", 0, run_paint, 0, 0 },                /* only after the one before */
    { "lbC0569E2", 0, run_cockpit, 0, 0 },              /* the same */
    { "updateWheelGraphics", 0, run_wheels, 0, 0 },
};

/*
 * The C version's memory. Copying and comparing all of it for every call is
 * slow. written[] marks the blocks where it may differ from the original's
 * memory, and changed[] those where that may differ from a saved .mem file.
 */
static uint8_t  changed[sizeof(written)];
static uint32_t return_to, return_sp, fuel_display, infinite, frame_end, paint_end, render_depth_code;
static uint32_t over_yes, over_no, replace_yes, replace_no;
static int      active, current, saved_mask, calls, errors;

/* What the C version played and drew, and how many of these the original did. */
static int      events[2048], event_count, position;

enum { SAMPLE, CRACK, HOLE, LAP_TIME, LAP_NUMBER, ICON, NOTHING, DRAWINGS };
#define EVENT(kind, a, b, c) ((kind) << 28 | (a) << 16 | (b) << 8 | (c))

/* Those routines of the original. */
static struct { const char *name; uint32_t entry; } drawings[DRAWINGS] = {
    { "playSample", 0 }, { "setPixelColor", 0 }, { "renderDamageBarSegment", 0 }, { "renderLapTimeDisplay", 0 },
    { "renderDigitAndAdvance", 0 }, { "renderCarIcon", 0 }, { "renderCharacter", 0 },
};

static void event(int e)
{
    if (event_count == sizeof(events) / sizeof(*events)) die("too many events");
    events[event_count++] = e;
}

static void check_game(const game_state *from)
{
    if (from != g) die("wrong game");
}

void play_sample(game_state *from, int number) { check_game(from); event(EVENT(SAMPLE, 0, 0, number)); }
void draw_crack(game_state *from, int x, int y, int colour) { check_game(from); event(EVENT(CRACK, x, y, colour)); }
void draw_hole(game_state *from, int n, int is_new) { check_game(from); event(EVENT(HOLE, 0, is_new, n)); }
void draw_lap_time(game_state *from, int slot, int row, int hundredths) { check_game(from); event(EVENT(LAP_TIME, slot, row, hundredths)); }
void draw_lap_number(game_state *from, int lap) { check_game(from); event(EVENT(LAP_NUMBER, 0, 0, lap)); }
void draw_icon(game_state *from, int icon) { check_game(from); event(EVENT(ICON, 0, 0, icon)); }
void draw_fuel(game_state *from) { check_game(from); }     /* test/panel.c */

int damage_bar_solid(game_state *from, int x, int y)
{
    const uint8_t *p;
    int            plane;

    check_game(from);
    p = mem + be32(mem + game_base + 0x5be84) + y * 40 + x / 8;
    for (plane = 0; plane < 4; plane++)
        if (p[plane * 8000] & 0x80 >> (x & 7)) return 1;
    return 0;
}

static uint8_t  case_at[MEM_SIZE];      /* 1 + the case that starts at an address */

static uint32_t block_size(uint32_t i)
{
    return i == GAME_SIZE / BLOCK ? GAME_SIZE % BLOCK : BLOCK;
}

/* Note a change that did not come from the 68000. */
static void touch(uint32_t offset, uint32_t size)
{
    written[offset / BLOCK] = written[(offset + size - 1) / BLOCK] = 1;
}

static void copy_block(uint8_t *to, const uint8_t *from, uint32_t i)
{
    memcpy(to + i * BLOCK, from + i * BLOCK, block_size(i));
}

static void compare(void)
{
    const uint8_t *now;
    uint32_t       i;

    now = mem + game_base;
    for (i = 0; i < sizeof(scratch) / sizeof(*scratch); i++)
        memcpy(before + scratch[i].offset, now + scratch[i].offset, scratch[i].size);
    if (position != event_count) {
        errors++;
        if (errors < 4) printf("call %d: %d events, want %d\n", calls, event_count, position);
    }
    for (i = 0; i < sizeof(written); i++)
        if (written[i] && memcmp(before + i * BLOCK, now + i * BLOCK, block_size(i))) break;
    if (i < sizeof(written)) {
        report(before, now, calls, errors < 3);
        errors++;
    }
}

static void differs(const char *what, int i, int got, int want)
{
    if (++errors < 4) printf("call %d: %s %d is %x, want %x\n", calls, what, i, got, want);
}

static void compare_far_points(void)
{
    int i, end;

    end = (be32(mem + game_base + FAR_END) - far_data) / 2;
    if (end < 0 || end > FAR_WORDS) return;             /* no track yet */
    if (g->far_end != end) { differs("far_end", 0, g->far_end, end); return; }
    for (i = 0; i < g->numTrackSegments; i++)
        if (g->far_start[i] != far_place(i)) { differs("far_start", i, g->far_start[i], far_place(i)); return; }
    for (i = 0; i < end; i++)
        if (g->far_points[i] != get(mem + far_data + i * 2, 2, 1)) {
            differs("far point", i, g->far_points[i], get(mem + far_data + i * 2, 2, 1));
            return;
        }
    for (i = 0; i < g->numTrackSegments; i++)
        if (g->render_depth[i] != mem[game_base + 0x57770 + i]) {
            differs("render_depth", i, g->render_depth[i], mem[game_base + 0x57770 + i]);
            return;
        }
}

static void compare_lines(void)
{
    const uint8_t *q, *p;
    const int16_t *line;
    uint32_t       want, got;
    int            count, i, k, n, is_far;

    count = get(mem + game_base + QUEUE_OFFSET, 2, 0) / 32;
    if (g->section_count != count) { differs("section_count", 0, g->section_count, count); return; }
    k = get(mem + game_base + 0x5ac2c, 2, 0) / 32;
    if (g->far_section != k) { differs("far_section", 0, g->far_section, k); return; }
    k = get(mem + game_base + 0x0d512, 2, 1);
    k = k < 0 ? -1 : k / 32;
    if (g->opponent_section != k) { differs("opponent_section", 0, g->opponent_section, k); return; }
    for (i = 0; i < count; i++) {
        q = mem + queue_data + i * 32;
        is_far = i >= g->far_section;
        for (k = 0; k < LINES; k++) {
            if (i == 1 && k < LEFT_POST && !had_near_lines) continue;    /* see hook() */
            want = be32(q + k * 4);
            if (want != NO_LINE) want = (want & 0xff000000) | ((want & 0xffffff) - line_data) / 2;
            got = g->sections[i].line[k];
            if (got != want) { differs("line", i * 100 + k, got, want); return; }
            if (got == NO_LINE) continue;
            line = LINE_AT(g, got);
            p = mem + line_data + (got & 0xffff) * 2;
            for (n = 0; n < 4 || line[n] != LINE_END; n++) {
                if (line[n] == get(p + n * 2, 2, 1)) continue;
                printf("section %d line %d: ", i, k);
                differs("word", n, line[n], get(p + n * 2, 2, 1));
                return;
            }
            if (get(p + n * 2, 2, 1) != LINE_END) { differs("end of line", i * 100 + k, n, 0); return; }
        }
        if (i == 0) {
            if (g->sections[0].flags != q[30]) differs("flags", 0, g->sections[0].flags, q[30]);
            continue;
        }
        if (g->sections[i].segment != q[28]) { differs("segment", i, g->sections[i].segment, q[28]); return; }
        if (g->sections[i].flags != q[30]) { differs("flags", i, g->sections[i].flags, q[30]); return; }
        if (is_far) continue;                   /* the rest is not set */
        if (g->sections[i].colour != q[29]) { differs("colour", i, g->sections[i].colour, q[29]); return; }
        if (g->sections[i].steering != q[31]) { differs("steering", i, g->sections[i].steering, q[31]); return; }
    }
}

static void compare_view(void)
{
    uint32_t want;
    int      x, y;

    for (y = VIEW_HEIGHT - 1; y >= 0; y--)
        for (x = 0; x < VIEW_WIDTH / 8; x++) {
            want = eight_pixels(mem + view_data + y * 40 + x);
            if (view[y * ROW_WORDS + x] == want) continue;
            differs("pixels", y * 1000 + x * 8, view[y * ROW_WORDS + x], want);
            return;
        }
}

/* The part that copyFastRenderBuffer copies. */
static void compare_screen(void)
{
    uint32_t want;
    int      x, y;

    for (y = VIEW_Y; y < WHEEL_BOTTOM; y++)
        for (x = VIEW_X / 8; x < (VIEW_X + VIEW_WIDTH) / 8; x++) {
            if (y >= VIEW_Y + VIEW_HEIGHT && x >= (VIEW_X + WHEEL_WIDTH) / 8 && x < (VIEW_X + VIEW_WIDTH - WHEEL_WIDTH) / 8) continue;
            want = eight_pixels(mem + screen_data + y * 40 + x);
            if (screen[y * ROW_WORDS + x] == want) continue;
            differs("screen", y * 1000 + x * 8, screen[y * ROW_WORDS + x], want);
            return;
        }
}

static void set_mask(int mask)
{
    m68k_set_reg(M68K_REG_SR, (m68k_get_reg(NULL, M68K_REG_SR) & ~0x700) | mask);
}

static void finish(void)
{
    if (current == COCKPIT) {   /* used here for something else, and not needed again */
        before[0x0d4a7] = mem[game_base + 0x0d4a7];
        touch(0x0d4a7, 1);
    }
    if (current != PAINT) compare();
    if (current == DISTANCE || current == BRIDGE) compare_far_points();
    if (current == RENDER) compare_lines();
    if (current == PAINT) compare_view();
    if (current == COCKPIT) compare_screen();
    active = 0;
    set_mask(saved_mask);
}

static void enter(int n)
{
    uint32_t sp, i;

    current = n;
    cases[n].calls++;
    sp = m68k_get_reg(NULL, M68K_REG_SP);
    return_to = be32(mem + sp);
    return_sp = sp + 4;
    saved_mask = m68k_get_reg(NULL, M68K_REG_SR) & 0x700;
    set_mask(0x700);
    active = 1;
    calls++;
    for (i = 0; i < sizeof(written); i++) {
        if (!written[i]) continue;
        copy_block(before, mem + game_base, i);
        written[i] = 0;
        changed[i] = 1;
    }
    if (n != PAINT && n != COCKPIT) g = &games[calls & 1];      /* these need the lines from RENDER */
    load_state(before);
    if (n == BRIDGE || n == RENDER) load_far_points();
    event_count = position = 0;
    game_data = before;
    g->infinite_boost = be32(mem + infinite) != 0;
    cases[n].run(word(M68K_REG_D1) & 0xff);
    if (out_of_range() && ++errors < 4) printf("call %d: %s is out of range\n", calls, out_of_range());
    store_state(before);
    if (n == SETUP) touch(0x003d6, 128);
    if (n == SETUP) touch(0x0d3f8, 0x0d6d0 - 0x0d3f8);
    if (n == BRIDGE) touch(0x10882, 0x3000);    /* the track data */
    for (i = 0; i < sizeof(fields) / sizeof(*fields); i++) touch(fields[i].offset, fields[i].bytes);
    touch(0x53ea2, 5);          /* the random numbers */
}

static void return_now(void)
{
    uint32_t sp;

    sp = m68k_get_reg(NULL, M68K_REG_SP);
    m68k_set_reg(M68K_REG_PC, be32(mem + sp));
    m68k_set_reg(M68K_REG_SP, sp + 4);
}

/* The original is about to play or draw something: check that C did as well. */
static void check_event(int kind)
{
    int d0, d1, d2, e;

    d0 = word(M68K_REG_D0) & 0xff;
    d1 = word(M68K_REG_D1) & 0xff;
    d2 = word(M68K_REG_D2) & 0xff;
    e = EVENT(kind, 0, 0, d0);
    if (kind == CRACK) {
        if (!d0) return;                    /* the black part */
        e = EVENT(CRACK, word(M68K_REG_D4) + 32, mem[game_base + 0x57baa] & 7, d0);
    }
    if (kind == HOLE) e = EVENT(HOLE, 0, d1 == 0x19, d2);
    if (kind == LAP_TIME) e = EVENT(LAP_TIME, d2, d1, d0 != 0);
    if (kind != NOTHING) {
        if (position >= event_count || events[position] != e) {
            if (++errors < 4) printf("call %d: want event %x\n", calls, e);
        }
        position++;
    }
    if (kind > HOLE) return_now();          /* only the bar affects the game */
}

/* The end of a part of the main loop. */
static void finish_part(int want)
{
    if (answer != want && ++errors < 4) printf("call %d: answer %d, want %d\n", calls, answer, want);
    finish();
    if (return_to == RETURN_TO) return_now();
}

static void hook(unsigned int pc)
{
    uint32_t sp;
    int      i;

    if (!active) {
        if (case_at[pc] - 1 == RENDER && mem[game_base + 0x0d442]) return;     /* it does not draw */
        if (case_at[pc] - 1 == SETUP && !mem[game_base + 0x0e32c]) return;    /* no track yet */
        if (case_at[pc]) enter(case_at[pc] - 1);
        return;
    }
    if (current == OVER || current == REPLACE) {
        if (pc == over_yes || pc == replace_yes) { finish_part(1); return; }
        if (pc == over_no || pc == replace_no) { finish_part(0); return; }
    }
    for (i = 0; i < DRAWINGS && current != PAINT; i++) {
        if (pc != drawings[i].entry) continue;
        if (current == COCKPIT && i != SAMPLE) return;  /* its pixels are compared */
        check_event(i);
        return;
    }
    if (pc == fuel_display) {   /* return without drawing */
        return_now();
        return;
    }
    sp = m68k_get_reg(NULL, M68K_REG_SP);
    if (current == LOCATE) {
        if (pc != frame_end || sp != return_sp - 4) return;
        finish();
        if (!mem[game_base + 0x0d442]) enter(RENDER);
        return;
    }
    if (current == RENDER) {
        /*
         * At the start of a segment the original can take a flag of the section
         * behind the opponent from the wrong table. The port does not.
         */
        if (pc == render_depth_code) m68k_set_reg(M68K_REG_A1, queue_data);
        if (pc != cases[PAINT].entry || sp != return_sp - 4) return;
        finish();
        /*
         * If the car is on the first section of the view, the original leaves
         * four lines of the nearest one as they were in an earlier frame, and
         * may draw them. The port has no lines there.
         */
        for (i = 0; i < LEFT_POST && !had_near_lines; i++) put(mem + queue_data + 32 + i * 4, 4, (int) NO_LINE);
        enter(PAINT);
        return;
    }
    if (current == PAINT) {
        if (pc != paint_end || sp != return_sp - 4) return;
        finish();
        enter(COCKPIT);
        return;
    }
    if (current != OVER && current != REPLACE && pc == return_to && sp == return_sp) finish();
}

/* Values that may be changed at random; the others select track data. */
static const struct { uint32_t offset; int size; } loose[] = {
    { 0x0d401, 1 }, { 0x0d446, 1 }, { 0x0d446, 1 }, { 0x0d44f, 1 }, { 0x0d451, 1 },
    { 0x0d456, 1 }, { 0x0d470, 1 }, { 0x0d472, 1 }, { 0x0d474, 1 }, { 0x0d475, 1 },
    { 0x0d49c, 1 }, { 0x0d49e, 1 }, { 0x0d49f, 1 }, { 0x0d4b8, 1 }, { 0x0d4c4, 1 }, { 0x0d4c6, 1 }, { 0x0d4c7, 1 },
    { 0x0d4c7, 1 }, { 0x0d4cd, 1 }, { 0x0d4df, 1 }, { 0x0d4e1, 1 }, { 0x0d4ee, 2 },
    { 0x0d500, 2 }, { 0x0d528, 2 }, { 0x0d53a, 2 }, { 0x0d55a, 2 }, { 0x0d55c, 2 }, { 0x0d55e, 2 },
    { 0x0d560, 2 }, { 0x0d5a2, 1 }, { 0x0d5a6, 2 }, { 0x0d5d0, 2 }, { 0x0d5de, 2 },
    { 0x0d5e4, 2 }, { 0x0d5e6, 2 }, { 0x0d5e8, 2 }, { 0x0d5ea, 2 }, { 0x0d5ec, 2 },
    { 0x0d5ee, 2 }, { 0x0d5f0, 2 }, { 0x0d5f2, 2 }, { 0x0d5f4, 2 }, { 0x0d61a, 2 },
    { 0x0d61c, 2 }, { 0x0d61e, 2 }, { 0x0d620, 2 }, { 0x0d624, 2 }, { 0x0d62a, 2 },
    { 0x0d62e, 2 }, { 0x0d638, 2 }, { 0x0d654, 2 }, { 0x0d656, 2 }, { 0x0d658, 2 }, { 0x0d65c, 2 },
    { 0x0d676, 2 }, { 0x0d678, 2 }, { 0x0e322, 1 }, { 0x0e333, 1 }, { 0x539b6, 1 },
    { 0x555e2, 1 }, { 0x557e0, 1 }, { 0x557e0, 1 },
};

static random_state seed;
static uint32_t     prepare_drawing;
static uint8_t     *game;

static int random_word(void)
{
    int high;

    high = next_random(&seed) & 0xff;
    return high << 8 | (next_random(&seed) & 0xff);
}

static void poke(uint32_t offset, int size, int v)
{
    put(game + offset, size, v);
    touch(offset, size);
}

/* Usually any value, but sometimes one next to a boundary. */
static int random_edge(int step)
{
    if (random_word() & 7) return random_word();
    return random_word() / step * step + random_word() % 3 - 1;
}

/* An opponent anywhere on a segment, with the player beside it or not. */
static void poke_opponent(int segment)
{
    static const uint32_t bytes[] = {       /* any value */
        0x0d43c, 0x0d445, 0x0d49d, 0x0d4b8, 0x0d4c7, 0x0d3fc, 0x0d3fd,
    }, words[] = { 0x0d676, 0x0d678, 0x0d67a };
    int ground, i;

    poke(0x0e322, 1, 0x80);
    poke(0x0d41d, 1, segment);
    poke(0x0d40c, 2, random_word() & 0x1ff);
    poke(0x0d4ed, 1, 0x20 + random_word() % 0xc1);
    poke(0x0d4a1, 1, random_word() & 3 ? game[0x0d4ed] + random_word() % 0x80 - 0x40 : random_word());
    poke(0x0d4c4, 1, random_word() & 7 ? 0x80 : 0);
    poke(0x0d474, 1, random_word() & 7 ? 0 : 1);
    poke(0x0d47e, 1, random_word() & 0x80);
    poke(0x0d444, 1, random_word() & 0x80);
    poke(0x0d4cd, 1, random_word() & 0x80);
    poke(0x0d4c0, 1, random_word() & 1 ? random_word() & 15 : 0);
    poke(0x0d4c2, 1, random_word() & 1 ? 0x10 : 0x08);
    poke(0x0d4c3, 1, random_word() & 1 ? random_word() & 31 : 0);
    poke(0x0d4eb, 1, random_word() & 0x80);
    poke(0x0d4ee, 2, random_word() & 0x7fff);
    poke(0x0e329, 1, random_word() % 12);
    for (i = 0; i < 7; i++) poke(bytes[i], 1, random_word());
    for (i = 0; i < 3; i++) poke(words[i], 2, (int16_t) random_word() >> (random_word() & 15));
    ground = random_word() & 0x1fff;
    for (i = 0; i < 3; i++) {
        poke(0x0d686 + i * 2, 2, ground + (random_word() & 0x3ff));
        poke(0x0d666 + i * 2, 2, ground + (random_word() & 0x3ff));
        poke(0x0d66e + i * 2, 2, (random_word() & 0x3ff) - 0x60);
    }
    if (!(random_word() & 7)) {             /* at rest */
        for (i = 0; i < 3; i++) {
            poke(0x0d666 + i * 2, 2, game[0x0d686 + i * 2] << 8 | game[0x0d687 + i * 2]);
            poke(0x0d66e + i * 2, 2, 0x28);
            poke(words[i], 2, 0);
        }
    }
    /* Often at the height of the player's car. */
    if (random_word() & 1) poke(0x0d666, 2, (game[0x0d5dc] << 13 | game[0x0d5dd] << 5) + (random_word() & 0x1ff) - 0x100);
}

static int random_decimal(int limit)
{
    int v;

    v = random_word() % limit;
    return v / 10 << 4 | v % 10;
}

/* Any damage, with the crack nearly up to date, and any state of the bar. */
static void poke_damage(const uint8_t *saved)
{
    uint32_t bar;
    int      level, i;

    /* Take away the cracks of earlier steps. */
    bar = be32(game + 0x5be84);
    for (i = 0; i < 4; i++) memcpy(mem + bar + i * 8000, saved + bar + i * 8000, 40 * 24);
    level = random_word() & 0xff;
    poke(0x0d455, 1, level);
    for (i = 0; i < 3; i++) poke(0x0d44f + i, 1, (level + random_word() % 40) > 255 ? 255 : level + random_word() % 40);
    poke(0x0d454, 1, random_word() & 3 ? 0x80 : 0);
    poke(0x57baa, 1, random_word() & 7);
    poke(0x0d473, 1, random_word() & 1 ? 0 : random_word() & 1 ? 0xff : random_word() & 31);
    poke(0x0d53a, 2, random_word() & 3 ? random_edge(0x1400) : random_word() & 0x1fff);
    poke(0x0e2cf, 1, random_word() % 11);
    poke(0x52fdb, 1, random_word() & 1 ? 0 : random_word() & 15);
    poke(0x0d4a9, 1, 1 + random_word() % 12);
    poke(0x0d46c, 1, random_word() & 1 ? 0 : random_word());
}

/* A car at or near the line, on any lap and with any times. */
static void poke_race(void)
{
    static const uint32_t flags[] = { 0x0d41e, 0x0d41f, 0x0d475, 0x0d47e, 0x0e322, 0x0d46f, 0x0d4c8 };
    int i, line;

    for (i = 0; i < 7; i++) poke(flags[i], 1, random_word() & 0x80);
    line = game[0x0e332];
    for (i = 0; i < 2; i++) {
        poke(0x0d41c + i, 1, random_word() & 3 ? line : random_word() & 1 ? game[0x0e31d] : random_word() % game[0x0e31a]);
        poke(0x0d420 + i, 1, random_word() % 5);
        poke(0x0d40a + i * 2, 2, random_word() & 0x1ff);
    }
    for (i = 0; i < 24; i++) {
        poke(0x0e208 + i, 1, random_decimal(random_word() & 1 ? 2 : 10));
        poke(0x0e220 + i, 1, random_word() & 7 ? random_decimal(60) : 0x59);
        poke(0x0e238 + i, 1, random_decimal(100));
        if (random_word() & 7) continue;    /* often much the same as another */
        line = random_word() % 24;
        poke(0x0e208 + i, 1, game[0x0e208 + line]);
        poke(0x0e220 + i, 1, game[0x0e220 + line]);
        if (random_word() & 1) poke(0x0e238 + i, 1, game[0x0e238 + line]);
    }
    poke(0x0d49c, 1, random_word() & 3 ? 0 : random_word());
    poke(0x0d4a9, 1, 1 + random_word() % 12);
    poke(0x0d4cc, 1, random_word() & 1 ? 0 : random_word() % (random_word() & 1 ? 16 : 256));
    poke(0x0d4cf, 1, random_word());
    poke(0x0d4af, 1, random_word() & 3 ? 0 : 4);
    poke(0x0d4b1, 1, random_word());
    poke(0x0d4b2, 1, random_word() & 0x40);
    poke(0x0d4b4, 1, random_word());
    poke(0x0d46c, 1, random_word() & 1 ? 0 : random_word() % (random_word() & 1 ? 8 : 256));
    poke(0x0d4df, 1, random_word() & 1 ? 0 : random_word());
    poke(0x0d53e, 2, random_word() & 1 ? 0 : random_word());
    poke(0x0d499, 1, random_word() & 7 ? 4 : 1);
    poke(0x50479, 1, random_word() % 12);
    poke(0x4953c, 1, 0);                    /* no network */
}

static void poke_bridge(void)
{
    poke(0x0e333, 1, random_word() & 7 ? 5 : random_word() & 7);
    poke(0x0d41c, 1, 0x2e + random_word() % 13);
    poke(0x0d41d, 1, 0x2e + random_word() % 13);
    poke(0x0d43f, 1, random_word() & 1 ? 0x0c : 0);
    /* Set, the far points of the bridge change too. A shorter track has none. */
    poke(0x0d471, 1, game[0x0e31a] > 0x34 && random_word() & 1 ? 0x80 : 0);
    poke(0x0d4a9, 1, 1 + random_word() % 12);
    poke(0x0d4b0, 1, random_word() % 0xc0);
}

static void poke_fall(void)
{
    if (random_word() & 3) poke(0x0d49c, 1, 0x80 | random_word());
    poke(0x0d4a9, 1, 1 + random_word() % 12);
    poke(0x0d441, 1, random_word() & 1 ? random_word() % 14 : random_word() % 97);
    poke(0x0d5d0, 2, random_edge(0x200));
}

/* Dust in the air, the chains, any wheels and a message or none. */
static void poke_cockpit(void)
{
    static const uint8_t messages[] = { 0x00, 2, 0x08, 4, 0x1c, 4, 0x2c, 4, 0x3c, 4, 0x4c, 2, 0x54, 4 };
    int i;

    poke(0x0d49c, 1, random_word() & 1 ? 0x80 : 0);
    poke(0x0d4df, 1, random_word() & 1 ? 0 : random_word());
    poke(0x0d47e, 1, random_word() & 7 ? 0x80 : 0);
    poke(0x0d4da, 1, random_word() & 1 ? 0 : random_word());
    poke(0x0d5a2, 1, random_word() & 1 ? 0 : 2);
    poke(0x0d65c, 1, random_word() & 7 ? random_word() & 0x3f : random_word());
    poke(0x0d4ac, 1, random_word());
    poke(0x539b7, 1, random_word() % 7);
    for (i = 0; i < 32; i++) {
        poke(0x0dc80 + i * 2, 2, random_word() & 7 ? random_word() & 0xff : random_word());
        poke(0x0dcc0 + i * 2, 2, random_word() & 7 ? random_word() & 0x7f : random_word());
        poke(0x0dd00 + i * 2, 2, random_word() % 17 - 8);
        poke(0x0dd40 + i * 2, 2, random_word() % 33 - 16);
    }
    poke(0x0d4ea, 1, random_word() & 1 ? 0x60 : random_word() % 0xb1);
    poke(0x0d4e9, 1, random_word() & 31);
    for (i = 0; i < 2; i++) poke(0x0d614 + i * 2, 2, (random_word() & 0xfff) - 0x200);
    poke(0x0d4dd, 1, random_word() & 1 ? 0xba : 0x92);
    poke(0x0d4db, 1, random_word() % 3);
    poke(0x0d469, 1, random_word() % 3);
    poke(0x0d462, 1, random_word() & 0x80);
    i = random_word() % 7;
    poke(0x4ff5b, 1, messages[i * 2]);
    poke(0x4ff5a, 1, messages[i * 2 + 1]);
    poke(0x0d48e, 1, random_word() & 0x80);
    poke(0x0d46c, 1, random_word() & 1 ? random_word() & 7 : random_word());
    poke(0x0d488, 1, random_word() & 1);
    poke(0x0d4a4, 1, random_word() & 7 ? 0 : 0x80);
    poke(0x0d472, 1, random_word() & 7 ? 0x80 : 0);
}

static void call_case(int n)
{
    call(cases[n].entry);
    if (active) finish();       /* call() stops before the hook sees the return */
}

static void run_random(const char *path)
{
    uint8_t *saved;
    long     size;
    int      n, i, k, v, segment, square;

    seed.high = 0x12345678;
    seed.low = 0x9a;
    saved = load(path, &size);
    if (size != MEM_SIZE) die("bad memory file");
    for (i = 0; path[i]; i++) seed.high = seed.high * 31 + path[i];
    game = mem + game_base;
    memcpy(mem, saved, MEM_SIZE);
    memset(written, 1, sizeof(written));
    for (n = 0; n < STEPS; n++) {
        for (i = 0; i < (int) sizeof(written); i++) {
            if (!changed[i] && !written[i]) continue;
            copy_block(game, saved + game_base, i);
            changed[i] = 0;
            written[i] = 1;
        }
        poke(0x0d41c, 1, next_random(&seed) % game[0x0e31a]);
        poke(0x0d410, 2, (next_random(&seed) & 0xfff) - 0x400);
        for (i = next_random(&seed) & 15; i >= 0; i--) {
            k = (next_random(&seed) & 0xff) % (sizeof(loose) / sizeof(*loose));
            v = (int16_t) random_word();
            v >>= next_random(&seed) & 7;
            if (loose[k].size == 1 && v & 1) v = 0;
            poke(loose[k].offset, loose[k].size, v);
        }
        call_case(PHYSICS);
        poke(0x0d447, 1, random_word() & 31);   /* the controls */
        poke(0x0d47e, 1, random_word() & 3 ? 0x80 : 0);
        poke(0x0d4a8, 1, random_word() & 0x80);
        poke(0x0d43d, 1, random_word() & 3);
        poke(0x0d3fa, 2, random_word());        /* the force of the engine */
        i = random_word() % 100;
        poke(0x0e320, 1, random_word() & 7 ? i / 10 << 4 | i % 10 : 0);
        mem[infinite + 3] = random_word() & 1;
        if (random_word() & 1) poke(0x0d4df, 1, 0);
        if (random_word() & 1) poke(0x0d5a2, 1, 0);
        if (!(random_word() & 7)) poke(0x0d630, 2, random_edge(0x100));
        call_case(INPUT);
        poke(0x0d534, 2, random_word() & 7 ? random_word() & 0x1fff : random_word());
        call_case(PITCH);
        poke_damage(saved);
        call_case(DAMAGE);
        poke_race();
        call_case(TIMERS);
        poke_race();
        call_case(OVER);
        poke_race();
        poke_fall();
        call_case(REPLACE);
        poke_bridge();
        call_case(BRIDGE);

        /* Put the car near a segment, or sometimes anywhere. */
        segment = random_word() % game[0x0e31a];
        square = game[0x0de88 + segment];
        k = (square & 15) * 0x80 + (random_word() & 0xff) - 0x40;
        v = (square >> 4) * 0x80 + (random_word() & 0xff) - 0x40;
        if (!(random_word() & 7)) k = (int16_t) random_word() >> (random_word() & 7);
        if (!(random_word() & 7)) v = (int16_t) random_word() >> (random_word() & 7);
        poke(0x0d5d8, 2, k);
        poke(0x0d5e0, 2, v);
        poke(0x0d5da, 2, random_word() & 3 ? random_word() : 0);
        poke(0x0d5e2, 2, random_word() & 3 ? random_word() : 0);
        poke(0x0d5e6, 2, random_edge(0x2000));
        if (!(random_word() & 7)) poke(0x0d638, 2, 0x4ff + random_word() % 3);
        if (!(random_word() & 7)) {     /* another of the types that tracks use */
            k = 0x0deec + random_word() % game[0x0e31a];
            poke(k, 1, (game[k] & 0xf0) | "\0\1\3\4"[random_word() & 3]);
        }
        for (i = 0; i < 32; i++) poke(0x0dcc0 + i * 2, 2, i);
        call(prepare_drawing);                  /* CAMERA, then empty the list of lines */
        poke(0x0d442, 1, 1);                    /* framesToProcess: do not draw */
        if (random_word() & 7) poke_opponent(random_word() & 3 ? segment : random_word() % game[0x0e31a]);
        else poke(0x0e322, 1, 0);               /* no opponent */
        poke(0x4953c, 1, 0);                    /* no network */
        call_case(LOCATE);
        poke(0x0d442, 1, 0);
        if (game[0x0d41c] >= game[0x0e31a]) poke(0x0d41c, 1, segment);    /* left there by poke_bridge() */
        poke_cockpit();
        call_case(RENDER);
        poke(0x0d4e3, 1, random_word());
        poke(0x0d560, 2, random_word());
        poke(0x0d630, 2, random_word());
        call_case(WHEELS);
        if (n % 4) continue;
        poke(0x0e2d0, 1, random_word() & 1 ? 0x0b : 0);
        poke(0x0e2cf, 1, random_word() % 11);
        poke(0x0e32c, 1, 1 + random_word() % 99);
        poke(0x0e32d, 1, 1 + random_word() % 99);
        poke(0x50479, 1, random_word() % 12);
        call_case(SETUP);
        call_case(DISTANCE);
        /* After random changes some segments may have no far points; put the real ones back. */
        memcpy(mem + far_pointers, saved + far_pointers, 80 * 4);
        memcpy(mem + far_data, saved + far_data, FAR_WORDS * 2);
        m68k_set_reg(M68K_REG_D1, random_word() % game[0x0e31a]);
        call_case(PLACE);
        call_case(OPPONENT);
    }
    free(saved);
}

int main(int argc, char **argv)
{
    int i, n;

    for (i = 1; i < argc; i++) {
        memset(mem, 0, sizeof(mem));
        intena = intreq = joy1dat = 0;
        icr_a = icr_b = 0;
        fire = active = calls = errors = 0;
        speed = 1;
        memset(timer, 0, sizeof(timer));
        memset(written, 1, sizeof(written));
        start("data/StuntCarRacer.slave", "data/game.decrypted");
        maths_init(mem + game_base);
        game_data = mem + game_base;
        load_graphics();
        screen_data = symbol("fastRenderBuffer");
        for (n = 0; n < CASES; n++) {
            cases[n].entry = symbol(cases[n].name) + cases[n].skip;
            cases[n].calls = 0;
            if (n != PAINT && n != COCKPIT) case_at[cases[n].entry] = n + 1;
        }
        frame_end = cases[RENDER].entry;
        paint_end = symbol("lbC0569E2");
        render_depth_code = symbol("calculateRenderDepth");
        prepare_drawing = symbol("prepareFrameRendering");
        far_data = symbol("segmentGeometryData");
        far_pointers = symbol("segmentDataPointers");
        line_data = symbol("lineDrawingBuffer");
        queue_data = symbol("renderCommandQueue");
        for (n = 0; n < DRAWINGS; n++) drawings[n].entry = symbol(drawings[n].name);
        over_yes = symbol("lbC04EE34");
        over_no = symbol("continueGameLoop");
        replace_no = symbol("lbC04EF0E");
        replace_yes = replace_no - 18;      /* before disableAudio */
        infinite = symbol("infiniteBoost");
        fuel_display = symbol("updateBoostFuelDisplay.boostOk");
        m68k_set_instr_hook_callback(hook);
        if (strstr(argv[i], ".mem")) run_random(argv[i]);
        else run_script(argv[i], "build");
        printf("%s: calls", argv[i]);
        for (n = 0; n < CASES; n++) printf(" %d", cases[n].calls);
        printf(", %d differ\n", errors);
        if (errors || calls == 0) return 1;
    }
    return 0;
}
