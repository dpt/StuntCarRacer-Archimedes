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
#include "../src/physics.h"
#include "../src/position.h"
#include "../src/track.h"

/* Variables that later code never reads before writing. */
static const struct { uint32_t offset, size; const char *name; } scratch[] = {
    { 0x00c4c, 16, "audioChannelMasks, cleared by playSample" },
    { 0x0d418, 4, "tempByte1 to 4" },
    { 0x0d42b, 3, "displacement values" },
    { 0x0d4bb, 1, "trackSideIndicatorCopy" },
    { 0x0d4d5, 2, "gridLookupX, gridLookupY" },
    { 0x0d4f6, 2, "tempWord1" },
    { 0x0d4f8, 1, "tempWord2" },
    { 0x0d4f9, 1, "wheelDataOffset" },
    { 0x0d502, 8, "splineControlPoint1 to 4" },
    { 0x0d51c, 2, "lbW00D51C" },
    { 0x0d536, 2, "perspectiveDepthDivisor" },
    { 0x0d5cc, 4, "rotatedCameraX" },
    { 0x0d5d4, 4, "rotatedCameraZ" },
    { 0x577c0, 1, "transformedGridX" },
    { 0x577c2, 1, "transformedGridY" },
};

/* The number is D1 on entry. */
static void run_physics(int d1) { (void) d1; update_game_physics(); }
static void run_camera(int d1)  { (void) d1; calculate_camera_transform(); }
static void run_locate(int d1)  { (void) d1; locate_player(); }
static void run_grid(int d1)    { (void) d1; build_segment_grid(); }

enum { PHYSICS, CAMERA, LOCATE, PLACE, GRID, CASES };
static struct {
    const char *name;
    uint32_t    skip;           /* bytes of the routine to leave out */
    void      (*run)(int d1);
    uint32_t    entry;
    int         calls;
} cases[CASES] = {
    { "updateGamePhysics", 0, run_physics, 0, 0 },
    { "calculateCameraTransform", 0, run_camera, 0, 0 },
    { "processGameFrame", 6, run_locate, 0, 0 },        /* after prepareFrameRendering */
    { "initializePlayerAtSegment", 0, place_player, 0, 0 },
    { "initializeLookupTables", 0, run_grid, 0, 0 },
};

/*
 * The C version's memory. Copying and comparing all of it for every call is
 * slow. written[] marks the blocks where it may differ from the original's
 * memory, and changed[] those where that may differ from a saved .mem file.
 */
static uint8_t  before[GAME_SIZE];
static uint8_t  changed[sizeof(written)];
static uint32_t sample, return_to, return_sp, opponent, frame_ends[2];
static int      active, current, dropped, saved_mask, calls, errors, want_samples[8], samples, position;

void play_sample(int number)
{
    want_samples[samples++] = number;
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
    if (position != samples) {
        errors++;
        if (errors < 4) printf("call %d: %d samples, want %d\n", calls, samples, position);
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
    samples = position = 0;
    game_data = before;
    cases[n].run(word(M68K_REG_D1) & 0xff);
    store_state(before);
    for (i = 0; i < sizeof(fields) / sizeof(*fields); i++) touch(fields[i].offset, fields[i].bytes);
    touch(0x53ea2, 5);          /* the random numbers */
}

static void hook(unsigned int pc)
{
    uint32_t sp;

    if (!active) {
        if (case_at[pc]) enter(case_at[pc] - 1);
        return;
    }
    if (pc == sample) {
        if (position >= samples || want_samples[position] != (word(M68K_REG_D0) & 0xff)) {
            if (++errors < 4) printf("call %d: wrong sample\n", calls);
        }
        position++;
    }
    sp = m68k_get_reg(NULL, M68K_REG_SP);
    if (current == LOCATE) {
        if (pc == opponent) {   /* off the map: the opponent moves first, so do not compare */
            active = 0;
            dropped++;
            set_mask(saved_mask);
        } else if ((pc == frame_ends[0] || pc == frame_ends[1]) && sp == return_sp - 4) {
            finish();
        }
        return;
    }
    if (pc == return_to && sp == return_sp) finish();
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

static void call_case(int n)
{
    call(cases[n].entry);
    if (active) finish();       /* call() stops before the hook sees the return */
}

static void run_random(const char *path)
{
    uint8_t *saved;
    long     size;
    int      n, i, k, v, square;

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

        /* Put the car near a segment, or sometimes anywhere. */
        square = game[0x0de88 + random_word() % game[0x0e31a]];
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
        if (!(random_word() & 7)) {     /* a type of segment that does not belong */
            k = 0x0deec + random_word() % game[0x0e31a];
            poke(k, 1, (game[k] & 0xf0) | (random_word() & 3));
        }
        for (i = 0; i < 32; i++) poke(0x0dcc0 + i * 2, 2, i);
        call_case(CAMERA);
        poke(0x0d442, 1, 1);                    /* framesToProcess: do not draw */
        poke(0x0e322, 1, 0);                    /* no opponent */
        poke(0x4953c, 1, 0);                    /* no network */
        call_case(LOCATE);
        if (n % 4) continue;
        m68k_set_reg(M68K_REG_D1, random_word() % game[0x0e31a]);
        call_case(PLACE);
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
        fire = active = calls = errors = dropped = 0;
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
        opponent = symbol("processOpponentLogic");
        frame_ends[0] = symbol("processGameFrame.localGameMode");
        frame_ends[1] = symbol("processGameFrame.setupRendering");
        sample = symbol("playSample");
        m68k_set_instr_hook_callback(hook);
        if (strstr(argv[i], ".mem")) run_random(argv[i]);
        else run_script(argv[i], "build");
        printf("%s: calls", argv[i]);
        for (n = 0; n < CASES; n++) printf(" %d", cases[n].calls);
        printf(", %d not compared, %d differ\n", dropped, errors);
        if (errors || calls == 0) return 1;
    }
    return 0;
}
