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
#include "../src/display.h"
#include "../src/input.h"
#include "../src/opponent.h"
#include "../src/physics.h"
#include "../src/position.h"
#include "../src/race.h"
#include "../src/track.h"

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
    { 0x577c0, 1, "transformedGridX" },
    { 0x577c2, 1, "transformedGridY" },
    { 0x57bab, 1, "damageBarColor" },
    { 0x5bbe4, 0x32, "where to draw the holes, in graphicsRenderingParameters" },
};

/* The number is D1 on entry. */
static void run_physics(int d1) { (void) d1; update_game_physics(); }
static void run_camera(int d1)  { (void) d1; calculate_camera_transform(); }
static void run_locate(int d1)  { (void) d1; update_opponent(locate_player()); }
static void run_opponent(int d1) { (void) d1; place_opponent(); }
static void run_grid(int d1)    { (void) d1; build_segment_grid(); }
static void run_input(int d1)   { (void) d1; process_player_input(); }
static void run_pitch(int d1)   { (void) d1; update_engine_pitch(); }
static void run_damage(int d1)  { (void) d1; update_damage(); }
static void run_timers(int d1)  { (void) d1; update_timers(); }

static int answer;              /* of the parts of the main loop that decide */
static void run_over(int d1)    { (void) d1; answer = race_over(); }
static void run_replace(int d1) { (void) d1; answer = car_needs_replacing(); }

enum { PHYSICS, CAMERA, LOCATE, PLACE, GRID, INPUT, PITCH, OPPONENT, DAMAGE, TIMERS, OVER, REPLACE, CASES };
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
    { "initializePlayerAtSegment", 0, place_player, 0, 0 },
    { "initializeLookupTables", 0, run_grid, 0, 0 },
    { "processPlayerInput", 6, run_input, 0, 0 },       /* after readControllerInput */
    { "updateEngineAudioPitch", 0, run_pitch, 0, 0 },
    { "initializeTrackCoordinates", 0, run_opponent, 0, 0 },
    { "updateDamageAndTimers", 0, run_damage, 0, 0 },
    { "updateFrameThrottlingAndTimers", 0, run_timers, 0, 0 },
    { "checkGameEndConditions", -46, run_over, 0, 0 },
    { "continueGameLoop", 12, run_replace, 0, 0 },      /* after handlePause */
};

/*
 * The C version's memory. Copying and comparing all of it for every call is
 * slow. written[] marks the blocks where it may differ from the original's
 * memory, and changed[] those where that may differ from a saved .mem file.
 */
static uint8_t  before[GAME_SIZE];
static uint8_t  changed[sizeof(written)];
static uint32_t return_to, return_sp, fuel_display, infinite, frame_end;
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

void play_sample(int number)                        { event(EVENT(SAMPLE, 0, 0, number)); }
void draw_crack(int x, int y, int colour)           { event(EVENT(CRACK, x, y, colour)); }
void draw_hole(int n, int is_new)                   { event(EVENT(HOLE, 0, is_new, n)); }
void draw_lap_time(int slot, int row, int hundredths) { event(EVENT(LAP_TIME, slot, row, hundredths)); }
void draw_lap_number(int lap)                       { event(EVENT(LAP_NUMBER, 0, 0, lap)); }
void draw_icon(int icon)                            { event(EVENT(ICON, 0, 0, icon)); }

int damage_bar_solid(int x, int y)
{
    const uint8_t *p;
    int            plane;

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

static void set_mask(int mask)
{
    m68k_set_reg(M68K_REG_SR, (m68k_get_reg(NULL, M68K_REG_SR) & ~0x700) | mask);
}

static void finish(void)
{
    compare();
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
    load_state(before);
    event_count = position = 0;
    game_data = before;
    infinite_boost = be32(mem + infinite) != 0;
    cases[n].run(word(M68K_REG_D1) & 0xff);
    if (out_of_range() && ++errors < 4) printf("call %d: %s is out of range\n", calls, out_of_range());
    store_state(before);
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
        if (case_at[pc]) enter(case_at[pc] - 1);
        return;
    }
    if (current == OVER || current == REPLACE) {
        if (pc == over_yes || pc == replace_yes) { finish_part(1); return; }
        if (pc == over_no || pc == replace_no) { finish_part(0); return; }
    }
    for (i = 0; i < DRAWINGS; i++) {
        if (pc != drawings[i].entry) continue;
        check_event(i);
        return;
    }
    if (pc == fuel_display) {   /* return without drawing */
        return_now();
        return;
    }
    sp = m68k_get_reg(NULL, M68K_REG_SP);
    if (current == LOCATE) {
        if (pc == frame_end && sp == return_sp - 4) finish();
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

static void poke_fall(void)
{
    if (random_word() & 3) poke(0x0d49c, 1, 0x80 | random_word());
    poke(0x0d4a9, 1, 1 + random_word() % 12);
    poke(0x0d441, 1, random_word() & 1 ? random_word() % 14 : random_word() % 97);
    poke(0x0d5d0, 2, random_edge(0x200));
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
        call_case(CAMERA);
        poke(0x0d442, 1, 1);                    /* framesToProcess: do not draw */
        if (random_word() & 7) poke_opponent(random_word() & 3 ? segment : random_word() % game[0x0e31a]);
        else poke(0x0e322, 1, 0);               /* no opponent */
        poke(0x4953c, 1, 0);                    /* no network */
        call_case(LOCATE);
        if (n % 4) continue;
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
        for (n = 0; n < CASES; n++) {
            cases[n].entry = symbol(cases[n].name) + cases[n].skip;
            cases[n].calls = 0;
            case_at[cases[n].entry] = n + 1;
        }
        frame_end = symbol("processGameFrame.setupRendering");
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
