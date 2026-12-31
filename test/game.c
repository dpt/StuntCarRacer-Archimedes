/*
 * Whole races in C alone, beside the original's runMainGame.
 *
 * Usage: test-game MEMORY.mem [SEED]
 *
 * Both start from the same memory and get the same controls and times between
 * pictures. After each picture, the shown picture and all of the state must
 * match. The waits for the display are cut out of the original.
 */
#include "oracle.h"
#include "compare.h"
#include "../src/cockpit.h"
#include "../src/game.h"
#include "../src/input.h"
#include "../src/maths.h"
#include "../src/picture.h"
#include "../src/track.h"

#define PICTURES  6000              /* at most */
#define ICON_ROW  190               /* the original draws the icons only in fastRenderBuffer */

/* opponentTargetLateralPosition: each step sets it afresh, and the original counts particles in it. */
static const uint32_t ignored[] = { 0x0d4a7 };

static uint32_t pictures[2][PICTURE_HEIGHT * ROW_WORDS], wanted[PICTURE_HEIGHT * ROW_WORDS];
static uint32_t spread_bits[256], seed;
static uint32_t at_loop, at_input, at_pause, at_wait, pending;
static uint8_t *game, got[GAME_SIZE], want[GAME_SIZE];
static int      time_now, controls, count, laps, replaced, is_over, failed, started;

void play_sample(game_state *from, int number)
{
    (void) from;
    replaced += number == SAMPLE_ENGINE;
}

static unsigned chance(unsigned limit)
{
    seed = seed * 1664525 + 1013904223;
    return (seed >> 8) % limit;
}

static uint32_t eight_pixels(const uint8_t *p)
{
    return spread_bits[p[0]] | spread_bits[p[8000]] << 1 | spread_bits[p[16000]] << 2 | spread_bits[p[24000]] << 3;
}

static void compare(void)
{
    uint32_t *picture;
    int       i, x, y;

    /* The original has sprites for the wheels, and nothing that shows the icons. */
    picture = g->screen[shown_screen(g)];
    for (i = 0; i < PICTURE_HEIGHT * ROW_WORDS; i++) wanted[i] = eight_pixels(mem + be32(game + 0x5be88) + i);
    draw_wheel_sprites(g, wanted);
    for (i = 0; i < PICTURE_HEIGHT * ROW_WORDS && !failed; i++) {
        x = i % ROW_WORDS * 8;
        y = i / ROW_WORDS;
        if (y >= ICON_ROW && ((x >= 96 && x < 112) || (x >= 208 && x < 224))) continue;
        if (picture[i] == wanted[i]) continue;
        printf("picture %d: x %d y %d is %08x, want %08x\n", count, x, y, picture[i], wanted[i]);
        failed = 1;
    }
    memcpy(want, game, GAME_SIZE);
    memcpy(got, game, GAME_SIZE);
    store_state(got);
    for (i = 0; i < (int) (sizeof(ignored) / sizeof(*ignored)); i++) got[ignored[i]] = want[ignored[i]];
    failed |= report(got, want, count, 1);
}

/* Choose what happens before the next picture, and tell the original. */
static void prepare(int ticks)
{
    int i;

    for (i = 0; i < ticks; i++) race_tick(g);
    put(game + 0x52fdb, 1, g->creakingSoundCooldownTimer);
    put(game + 0x0d4db, 1, g->wheelRotationFrame);
    put(game + 0x0d534, 2, g->enginePitchAccumulator);
    for (i = 0; i < (int) (sizeof(fields) / sizeof(*fields)); i++)
        if (!strcmp(fields[i].name, "wheelAnimationAccumulator")) put(game + fields[i].offset, 1, g->wheelAnimationAccumulator);
    time_now = 1 + chance(12);
    if (!chance(6)) controls = (chance(16) ? INPUT_ACCELERATE : INPUT_BRAKE) | (chance(3) ? 0 : INPUT_BOOST) | "\0\0\0\4\10"[chance(5)];
    game[0x0d4a9] = time_now;
}

static void hook(unsigned int pc)
{
    if (mem[pending]) mem[pending] = 0;
    if (pc == at_input) {
        game[0x0d447] = controls;
        m68k_set_reg(M68K_REG_D0, controls);
    }
    if (pc == at_loop && !started) {
        started = 1;
        compare();
        prepare(0);
    }
    if (pc == at_pause || pc == at_wait) {
        g->inputStateFlags = controls;
        is_over = race_picture(g, time_now);
        count++;
        if (is_over != (pc == at_wait)) {
            printf("picture %d: the race %s\n", count, is_over ? "should not end" : "should end");
            failed = 1;
        }
        compare();
        if (laps < g->lapCounter[0]) laps = g->lapCounter[0];
        if (!is_over) prepare(time_now);
    }
}

static void patch(const char *name)
{
    uint32_t a;

    a = symbol(name);
    mem[a] = 0x4e;                  /* RTS */
    mem[a + 1] = 0x75;
}

int main(int argc, char **argv)
{
    uint32_t sp;
    long     size;
    int      i, k;

    if (argc < 2) return 2;
    seed = argc > 2 ? atoi(argv[2]) : 1;
    for (i = 0; i < 256; i++)
        for (k = 0; k < 8; k++) if (i & 0x80 >> k) spread_bits[i] |= 1u << k * 4;
    start("data/StuntCarRacer.slave", "data/game.decrypted");
    memcpy(mem, load(argv[1], &size), MEM_SIZE);
    game = mem + game_base;
    maths_init(game);
    game_data = load("data/game.decrypted", &size);
    load_graphics();
    game[0x0e322] = seed & 1 ? 0x80 : 0;                /* selectedTrackInDivision: an opponent or not */
    if (seed & 2) game[0x0e2d0] = 11 - game[0x0e2d0];   /* the other league */

    g->screen[0] = pictures[0];
    g->screen[1] = pictures[1];
    init_game(g);
    load_state(game);
    g->screen[0] = pictures[0];
    g->screen[1] = pictures[1];
    prepare_track(g);
    store_state(game);              /* the original starts with the same leftovers */
    start_race(g);

    patch("animatePaletteToTarget");
    patch("fadeToColor");
    patch("delayWithParam");
    at_loop = symbol("mainGameLoop");
    at_input = symbol("processPlayerInput") + 6;        /* after readControllerInput */
    at_pause = symbol("handlePause");
    at_wait = symbol("waitForFireButtonPress");
    patch("waitForFireButtonPress");
    pending = game_base + 0x0d116;
    m68k_set_instr_hook_callback(hook);
    put32(RETURN_TO, 0x60fe60fe);
    sp = MEM_SIZE - 0x100;
    put32(sp, RETURN_TO);
    m68k_set_reg(M68K_REG_SR, 0x2700);
    m68k_set_reg(M68K_REG_SP, sp);
    m68k_set_reg(M68K_REG_PC, symbol("runMainGame"));
    while (m68k_get_reg(NULL, M68K_REG_PC) != RETURN_TO && !failed && count < PICTURES) m68k_execute(SLICE);
    if (is_over) {
        end_race(g);
        memcpy(got, game, GAME_SIZE);
        store_state(got);
        for (i = 0; i < (int) (sizeof(ignored) / sizeof(*ignored)); i++) got[ignored[i]] = game[ignored[i]];
        failed |= report(got, game, count, 1);
    }
    printf("game: %s seed %s: %d pictures, %d laps, car placed %d times, %s: %s\n", argv[1], argc > 2 ? argv[2] : "1", count,
           laps, replaced, is_over ? "finished" : "not finished", failed ? "FAILED" : "ok");
    return failed;
}
