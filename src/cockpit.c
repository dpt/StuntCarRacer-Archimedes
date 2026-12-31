/*
 * The original's routine names are in the comments. The sparks and dust use the
 * game's random numbers, so they are part of what a replay has to repeat.
 */
#include "cockpit.h"
#include "maths.h"
#include "physics.h"
#include "picture.h"
#include "scene.h"
#include "state.h"

#define DUST_OFFSETS   0x5289c          /* dustCloudOffsetTable */
#define DUST_SEQUENCE  0x528ac          /* dustCloudAnimSequence */
#define MESSAGES       0x4ff5c          /* gameMessageTable */
#define SINE_TABLE     0x0e342

#define SAMPLE_EDGE    1
#define SAMPLE_GROUND  6

#define RIGHT_WHEEL    0x00             /* graphics, three of each */
#define LEFT_WHEEL     0x03
#define ENGINE         0x0a
#define LEFT_EXHAUST   0x0b
#define RIGHT_EXHAUST  0x0c
#define LEFT_TOP       0x0d
#define RIGHT_TOP      0x0e
#define CHAINS         0x13             /* two links on the left, two on the right */
#define FIRST_DUST     0x1d
#define WHEEL_SPRITES  0x25
#define HIGH_WHEEL     0x7e             /* above this, a wheel has another sprite */

#define PARTICLES      32
#define NO_PARTICLE    0xd2
#define MESSAGE_FIRE   0x3c             /* PRESS FIRE */

#define SPARK          3
#define SPARK_TIP      15

/* ---- Dust and sparks ---- */

void clear_dust(game_state *g)
{
    int i;

    for (i = 0; i < PARTICLES; i++) g->debrisParticleYPositions[i] = 0xd4;
}

static void plot(uint32_t *view, int x, int y, int colour)
{
    uint32_t *p;

    p = view + y * ROW_WORDS + (x >> 3);
    *p ^= (*p ^ colour * 0x11111111u) & 0xfu << (x & 7) * 4;
}

/* renderDustCloud */
static void draw_dust(game_state *g, uint32_t *screen, int i, int x, int y)
{
    int cloud, rows;

    cloud = game_data[DUST_SEQUENCE + ((i + g->frameCounter) & 15)];
    x = W(x - game_data[DUST_OFFSETS + cloud * 2 + 1] + VIEW_X);
    if (x < 0 || x >= 0xfe) return;
    rows = graphic_rows(FIRST_DUST + cloud);
    if (rows > VIEW_HEIGHT - y) rows = VIEW_HEIGHT - y;
    draw_graphic(screen, FIRST_DUST + cloud, x, y + VIEW_Y, rows);
}

/* validateAndRenderParticle: returns 0, and removes it, if it is out of the view. */
static int draw_particle(game_state *g, uint32_t *screen, int i)
{
    uint32_t *view;
    int       x, y, next;

    x = g->debrisParticleXPositions[i];
    y = g->debrisParticleYPositions[i];
    if (y < 1 || y >= VIEW_HEIGHT || x >= (NEGATIVE(g->offTrackStateFlags) ? VIEW_WIDTH : VIEW_WIDTH - 2)) {
        g->debrisParticleYPositions[i] = NO_PARTICLE;
        return 0;
    }
    if (NEGATIVE(g->offTrackStateFlags)) {
        draw_dust(g, screen, i, x, y);
        return 1;
    }
    view = screen + VIEW_Y * ROW_WORDS + VIEW_X / 8;
    next = (x & ~15) | ((x + 1) & 15);  /* the original stays in the same 16 pixels */
    plot(view, x, y, SPARK);
    plot(view, next, y, SPARK);
    plot(view, x, y - 1, SPARK);
    plot(view, next, y - 1, SPARK_TIP);
    return 1;
}

/* setParticleCountAndPlayGrindSound */
static void scrape(game_state *g, uint32_t *screen, int sample, int particles, int impact)
{
    int i, x, up;

    if (!g->wheelMovementActive) {
        clear_dust(g);
        return;
    }
    if (!g->grindSoundCooldownTimer) play_sample(g, sample);
    if (++g->grindSoundCooldownTimer > FRAMERATE_MULTIPLIER) g->grindSoundCooldownTimer = 0;

    for (i = particles - 1; i >= 0; i--) {
        if (!draw_particle(g, screen, i)) continue;
        g->debrisParticleYVelocities[i] = W(g->debrisParticleYVelocities[i] + 1);
        g->debrisParticleYPositions[i] = (g->debrisParticleYPositions[i] + g->debrisParticleYVelocities[i]) & 0xffff;
        g->debrisParticleXPositions[i] = (g->debrisParticleXPositions[i] + g->debrisParticleXVelocities[i]) & 0xffff;
    }
    for (i = particles - 1; i >= 0; i--) {
        if (g->debrisParticleYPositions[i] < VIEW_HEIGHT) continue;
        up = next_random(&g->random) & 7;
        up += impact >> (NEGATIVE(g->offTrackStateFlags) ? 2 : 3);
        g->debrisParticleYVelocities[i] = ~up;
        if (NEGATIVE(g->offTrackStateFlags)) {
            x = next_random(&g->random) & 0xff;
            g->debrisParticleYPositions[i] = (next_random(&g->random) & 7) + 0x76;
        } else {
            x = (next_random(&g->random) & 0x7f) + 0x40;
            g->debrisParticleYPositions[i] = (next_random(&g->random) & 7) + 0x77;
        }
        g->debrisParticleXPositions[i] = x;
        g->debrisParticleXVelocities[i] = (x - 0x80) >> 4;
        draw_particle(g, screen, i);
    }
}

/* handleGroundCollision */
static void scrape_ground(game_state *g, uint32_t *screen)
{
    int impact;

    impact = HIGH(g->carSpeedMagnitude);
    if (impact > 0x10 && impact < 0x80) impact = 0x10;
    g->sampleGroundCollisionPeriod = (next_random(&g->random) & 0x1c) + 0x1c2;
    scrape(g, screen, SAMPLE_GROUND, 16, impact);
}

/* handleEdgeCollision */
static void scrape_edge(game_state *g, uint32_t *screen)
{
    int impact, v;

    impact = HIGH(g->carSpeedMagnitude);
    if ((!g->wheelBouncePhaseAccumulator && !HIGH(g->trackOffsetAdjustment)) || NEGATIVE(g->offTrackStateFlags)
        || impact < 1 || impact >= 0x80) {
        if (!NEGATIVE(g->offTrackStateFlags)) g->grindSoundCooldownTimer = 0;
        return;
    }
    if (impact > 0x32) impact = 0x32;
    next_random(&g->random);             /* not used, but it moves the others on */
    v = impact >> 1;
    if (v > 0x1f) v = 0x1f;
    g->sampleGrindPeriod = (v ^ 0x1f) * 4 + 0xaa;
    scrape(g, screen, SAMPLE_EDGE, PARTICLES, impact);
}

/* ---- The car ---- */

/* updateChainAnimation: the chains that held the car go up. */
static void draw_chains(game_state *g, uint32_t *screen)
{
    int y;

    if (!g->raceStartTimer) {
        if (g->chainVerticalPosition <= 0x60) return;
        g->chainVerticalPosition = LOW(g->chainVerticalPosition - g->chainLiftVelocity);
        g->chainLiftVelocity = LOW(g->chainLiftVelocity + 8 / FRAMERATE_MULTIPLIER);
    }
    for (y = g->chainVerticalPosition - 0x30; y + 8 >= VIEW_Y; y -= 16) {
        draw_graphic(screen, CHAINS + 1, 64, y + 8, 8);
        draw_graphic(screen, CHAINS + 3, 240, y + 8, 8);
        if (y < VIEW_Y) return;
        draw_graphic(screen, CHAINS, 64, y, 8);
        draw_graphic(screen, CHAINS + 2, 240, y, 8);
    }
}

/* updateWheelSuspensionPosition */
void update_suspension(game_state *g)
{
    const uint8_t *p;
    int            i, v;

    for (i = 0; i < 2; i++) {
        v = W(g->clampedSuspension[i] + 0x100);
        if (v < 0) v = 0;
        if (v > 0x7ff) v = 0x7ff;
        p = game_data + SINE_TABLE + (LOW(~(v >> 3))) * 2;
        v = LOW(g->wheelBaseHeight + LOW(~(p[0] >> 3)));
        g->wheelBouncePhaseAccumulator <<= 1;
        if (g->wheelBouncePhaseAccumulator & 0x100 || v > 0xb9) v = 0xb9;
        g->wheelBouncePhaseAccumulator = LOW(g->wheelBouncePhaseAccumulator);
        if (v < 0x97) v = 0x97;
        v -= 0x32;
        if (i == 0) g->leftWheelHeight = v;
        else g->rightWheelHeight = v;
    }
}

static void draw_wheel(uint32_t *screen, int number, int x, int y)
{
    draw_graphic(screen, number, x, y, WHEEL_BOTTOM - 1 - y);
}

/* The original changes the flames with every frame. */
static void draw_flames(game_state *g, uint32_t *screen)
{
    static const uint8_t left[] = { 0x06, 0x07, 0x31 }, right[] = { 0x08, 0x09, 0x32 };

    if (!g->boostActiveFlag) return;
    if (++g->flameAnimationFrame >= 3) g->flameAnimationFrame = 0;
    draw_placed(screen, left[g->flameAnimationFrame]);
    draw_placed(screen, right[g->flameAnimationFrame]);
}

/* updateGameMessageDisplay: each group of four has a flag, then three characters. */
static void draw_message(game_state *g, uint32_t *screen)
{
    const uint8_t *p;
    int            timer, colour, x, y, groups, i;

    timer = g->blinkCountdownTimer;
    if (!NEGATIVE(g->gameMessageActiveFlag) || NEGATIVE(g->pauseState)) return;
    if (((timer > 0 && timer < 3) || NEGATIVE(timer)) && g->gameMessageIndex != MESSAGE_FIRE) return;
    if (!NEGATIVE(g->frameProcessingFlag)) return;       /* setting up: the original's is not seen */
    colour = g->blinkFlag ? 15 : 0;
    p = game_data + MESSAGES + g->gameMessageIndex;
    x = 136;
    y = g->gameMessageMode == 2 ? 37 : 32;
    for (groups = g->gameMessageMode; groups > 0; groups--) {
        if (*p++ == '!') {              /* the second row */
            x = 136;
            y = 42;
        }
        for (i = 0; i < 3; i++, p++) {
            if (*p == '<') {            /* half a space */
                x += 4;
                continue;
            }
            draw_character(screen, x, y, *p, colour);
            x += 8;
        }
    }
}

/* From lbC0569E2 */
void draw_cockpit(game_state *g, uint32_t *screen)
{
    if (!g->raceStartTimer && NEGATIVE(g->offTrackStateFlags)) scrape_ground(g, screen);
    scrape_edge(g, screen);
    draw_chains(g, screen);
    draw_placed(screen, LEFT_TOP);
    draw_placed(screen, RIGHT_TOP);
    update_suspension(g);
    draw_wheel(screen, RIGHT_WHEEL + g->wheelRotationFrame, 256, g->rightWheelHeight);
    draw_wheel(screen, LEFT_WHEEL + 2 - g->wheelRotationFrame, 32, g->leftWheelHeight);
    draw_placed(screen, ENGINE);
    draw_placed(screen, LEFT_EXHAUST);
    draw_placed(screen, RIGHT_EXHAUST);
    draw_flames(g, screen);
    draw_message(g, screen);
}

/* updateWheelGraphics, in two parts */
void turn_wheels(game_state *g)
{
    g->wheelAnimationAccumulator += HIGH(g->wheelSpeed);
    if (g->wheelAnimationAccumulator < 0x100) return;
    g->wheelAnimationAccumulator -= 0x100;
    g->wheelRotationFrame += g->carLocalVelocity[Z] < 0 ? 2 : 1;
    if (g->wheelRotationFrame >= 3) g->wheelRotationFrame -= 3;
}

void draw_wheel_sprites(game_state *g, uint32_t *screen)
{
    int left, right;

    right = WHEEL_SPRITES + g->wheelRotationFrame;
    left = WHEEL_SPRITES + 5 - g->wheelRotationFrame;
    draw_sprite(screen, right + (g->rightWheelHeight < HIGH_WHEEL ? 6 : 0), g->rightWheelHeight);
    draw_sprite(screen, left + (g->leftWheelHeight < HIGH_WHEEL ? 6 : 0), g->leftWheelHeight);
}
