/*
 * Run update_game_physics beside the original in recorded races.
 *
 * Usage: test-physics SCRIPT|MEMORY.mem...
 *
 * Each time the original enters updateGamePhysics, the C version starts from
 * the same memory. When the original returns, all of the game's memory must
 * match, apart from the scratch variables listed below.
 *
 * A .mem file, saved by build/ref in a race, is a starting point for steps
 * with random changes. These reach code that the races do not.
 */
#include "oracle.h"
#include "compare.h"
#include "../src/physics.h"

/* Variables that later code never reads before writing. */
static const struct { uint32_t offset, size; const char *name; } scratch[] = {
    { 0x00c4c, 16, "audioChannelMasks, cleared by playSample" },
    { 0x0d418, 4, "tempByte1 to 4" },
    { 0x0d42b, 3, "displacement values" },
    { 0x0d4bb, 1, "trackSideIndicatorCopy" },
    { 0x0d4f6, 2, "tempWord1" },
    { 0x0d4f9, 1, "wheelDataOffset" },
    { 0x0d502, 8, "splineControlPoint1 to 4" },
};

static uint8_t  before[GAME_SIZE];
static uint32_t entry, sample, return_to, return_sp;
static int      active, saved_mask, calls, errors, want_samples[8], samples, position;

void play_sample(int number)
{
    want_samples[samples++] = number;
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
    if (report(before, now, calls, errors < 3)) errors++;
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

static void hook(unsigned int pc)
{
    uint32_t sp;

    if (!active) {
        if (pc != entry) return;
        sp = m68k_get_reg(NULL, M68K_REG_SP);
        return_to = be32(mem + sp);
        return_sp = sp + 4;
        saved_mask = m68k_get_reg(NULL, M68K_REG_SR) & 0x700;
        set_mask(0x700);
        active = 1;
        calls++;
        memcpy(before, mem + game_base, GAME_SIZE);
        load_state(before);
        samples = position = 0;
        game_data = before;
        update_game_physics();
        store_state(before);
        return;
    }
    if (pc == sample) {
        if (position >= samples || want_samples[position] != (word(M68K_REG_D0) & 0xff)) {
            if (++errors < 4) printf("call %d: wrong sample\n", calls);
        }
        position++;
    }
    if (pc != return_to || m68k_get_reg(NULL, M68K_REG_SP) != return_sp) return;
    finish();
}

/* Values that may be changed at random; the others select track data. */
static const struct { uint32_t offset; int size; } loose[] = {
    { 0x0d401, 1 }, { 0x0d446, 1 }, { 0x0d446, 1 }, { 0x0d44f, 1 }, { 0x0d451, 1 },
    { 0x0d456, 1 }, { 0x0d470, 1 }, { 0x0d472, 1 }, { 0x0d474, 1 }, { 0x0d475, 1 },
    { 0x0d49c, 1 }, { 0x0d4b8, 1 }, { 0x0d4c4, 1 }, { 0x0d4c6, 1 }, { 0x0d4c7, 1 },
    { 0x0d4c7, 1 }, { 0x0d4cd, 1 }, { 0x0d4df, 1 }, { 0x0d4e1, 1 }, { 0x0d4ee, 2 },
    { 0x0d500, 2 }, { 0x0d53a, 2 }, { 0x0d55a, 2 }, { 0x0d55c, 2 }, { 0x0d55e, 2 },
    { 0x0d560, 2 }, { 0x0d5a2, 1 }, { 0x0d5a6, 2 }, { 0x0d5d0, 2 }, { 0x0d5de, 2 },
    { 0x0d5e4, 2 }, { 0x0d5e6, 2 }, { 0x0d5e8, 2 }, { 0x0d5ea, 2 }, { 0x0d5ec, 2 },
    { 0x0d5ee, 2 }, { 0x0d5f0, 2 }, { 0x0d5f2, 2 }, { 0x0d5f4, 2 }, { 0x0d61a, 2 },
    { 0x0d61c, 2 }, { 0x0d61e, 2 }, { 0x0d620, 2 }, { 0x0d624, 2 }, { 0x0d62a, 2 },
    { 0x0d62e, 2 }, { 0x0d654, 2 }, { 0x0d656, 2 }, { 0x0d658, 2 }, { 0x0d65c, 2 },
    { 0x0d676, 2 }, { 0x0d678, 2 }, { 0x0e322, 1 }, { 0x0e333, 1 }, { 0x539b6, 1 },
    { 0x555e2, 1 }, { 0x557e0, 1 }, { 0x557e0, 1 },
};

static void run_random(const char *path)
{
    random_state random = { 0x12345678, 0x9a };
    uint8_t *saved, *game;
    long     size;
    int      n, i, k, v;

    saved = load(path, &size);
    if (size != MEM_SIZE) die("bad memory file");
    for (i = 0; path[i]; i++) random.high = random.high * 31 + path[i];
    game = mem + game_base;
    memcpy(mem, saved, MEM_SIZE);
    for (n = 0; n < 20000; n++) {
        memcpy(game, saved + game_base, GAME_SIZE);
        game[0x0d41c] = next_random(&random) % game[0x0e31a];
        put(game + 0x0d410, 2, (next_random(&random) & 0xfff) - 0x400);
        for (i = next_random(&random) & 15; i >= 0; i--) {
            k = (next_random(&random) & 0xff) % (sizeof(loose) / sizeof(*loose));
            v = (int16_t) ((next_random(&random) & 0xff) << 8 | (next_random(&random) & 0xff));
            v >>= next_random(&random) & 7;
            if (loose[k].size == 1 && v & 1) v = 0;
            put(game + loose[k].offset, loose[k].size, v);
        }
        call(entry);
        finish();               /* call() stops before the hook sees the return */
    }
    free(saved);
}

int main(int argc, char **argv)
{
    int i;

    for (i = 1; i < argc; i++) {
        memset(mem, 0, sizeof(mem));
        intena = intreq = joy1dat = 0;
        icr_a = icr_b = 0;
        fire = active = calls = errors = 0;
        speed = 1;
        memset(timer, 0, sizeof(timer));
        start("data/StuntCarRacer.slave", "data/game.decrypted");
        maths_init(mem + game_base);
        entry = symbol("updateGamePhysics");
        sample = symbol("playSample");
        m68k_set_instr_hook_callback(hook);
        if (strstr(argv[i], ".mem")) run_random(argv[i]);
        else run_script(argv[i], "build");
        printf("%s: %d steps, %d differ\n", argv[i], calls, errors);
        if (errors || calls == 0) return 1;
    }
    return 0;
}
