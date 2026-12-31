/*
 * Compare load_track with the original processTrackDataBuffer, for every
 * track in both leagues, with 50 random seeds each.
 */
#include "oracle.h"
#include "compare.h"
#include "../src/track.h"

/* Variables that later code never reads before writing-> */
static const struct { uint32_t offset, size; } scratch[] = {
    { 0x0d41a, 2 },     /* tempByte3 and 4 */
    { 0x0d448, 1 },     /* segmentRepeatCounter */
    { 0x0d48b, 1 },     /* currentTrackCoordinate */
    { 0x0d490, 1 },     /* renderModeFlag */
    { 0x0d4f6, 4 },     /* tempWord1 and 2 */
    { 0x0d555, 1 },     /* previousSegmentProperties */
    { 0x0d5c0, 2 },     /* rawTrackDataOffset */
};

void play_sample(game_state *from, int number) { (void) from; (void) number; }

int main(void)
{
    static uint8_t copy[GAME_SIZE];
    uint8_t       *game;
    uint32_t       entry, s;
    long           size;
    int            n;

    start("data/StuntCarRacer.slave", "data/game.decrypted");
    entry = symbol("processTrackDataBuffer");
    memcpy(mem, load("build/runs/track11/track11.mem", &size), MEM_SIZE);
    game = mem + game_base;
    maths_init(game);
    for (n = 0; n < 800; n++) {
        game[0x0e333] = n & 7;                  /* currentTrackID */
        game[0x0e2d0] = n >> 3 & 1;             /* currentPlayerContext */
        game[0x50476] = n % 5 == 0;             /* additionalPlayerCount */
        game[0x0e335] = n % 3 == 0;             /* currentRaceNumber */
        put(game + 0x53ea2, 4, 0x12345678 * (n + 1));
        memcpy(copy, game, GAME_SIZE);
        g = &games[n & 1];
        load_state(copy);
        game_data = copy;
        load_track(g);
        store_state(copy);
        m68k_set_reg(M68K_REG_D1, n & 7);
        call(entry);
        for (s = 0; s < sizeof(scratch) / sizeof(*scratch); s++)
            memcpy(copy + scratch[s].offset, game + scratch[s].offset, scratch[s].size);
        if (report(copy, game, n, 1)) return 1;
        if (n < 8) printf("track %d: %d segments, %d obstacles\n", n, g->numTrackSegments, g->obstacleCount);
    }
    puts("track ok");
    return 0;
}
