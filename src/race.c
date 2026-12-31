/*
 * Damage, lap times and the end of a race.
 *
 * Times are packed decimal: minutes, seconds and hundredths, each in an array
 * with one entry for each of the slots below.
 *
 * Comments name the original routines. The serial link is left out.
 */
#include "race.h"
#include "display.h"
#include "physics.h"
#include "state.h"
#include "track.h"

#define TIMESTEP         39     /* added to a byte: each carry is a clock tick */
#define TICK             0x14   /* hundredths of a second, for each 50th */
#define IMPACT_COOLDOWN  0xff
#define CREAK_COOLDOWN   17
#define HOLE_VELOCITY    0x1400
#define MOST_DAMAGE      0xf0
#define BAR_LEFT         40     /* x of the damage bar */
#define LAP_TIME_SHOWN   (27 * 6)
#define LAPS             4
#define LEAGUE_VALUES    0x1176c        /* playerContextConfiguration */

enum { SAMPLE_CREAK = 4, SAMPLE_HOLE = 5 };
enum { MESSAGE_WRECKED = 0, MESSAGE_WON = 0x08, MESSAGE_LOST = 0x1c, MESSAGE_FINISHED = 0x54 };

/* Slots 0 to 11 hold the drivers' best laps, and the next 12 their totals. */
enum { PLAYER, OPPONENT, FASTEST_LAP, TOTALS = 12, BEST_LAP = 12, BEST_RACE, LAP_RECORD, RACE_RECORD };

static void show_message(game_state *g, int message, int mode)
{
    g->gameMessageActiveFlag = 0x80;
    g->gameMessageIndex = message;
    g->gameMessageMode = mode;
}

/* initiateCarWreck */
static void wreck_car(game_state *g)
{
    if (g->blinkCountdownTimer) return;
    g->trackOffsetAdjustment = (g->trackOffsetAdjustment & ~0xff00) | 0x0200;
    g->wheelBaseHeight = 0x92;
    g->blinkCountdownTimer = 60;
    show_message(g, MESSAGE_WRECKED, 2);
}

/* The crack wanders up and down as it grows. */
static int next_crack_row(game_state *g, int row)
{
    int bits;

    bits = next_random(&g->random);
    if (!(bits & 1)) return row;
    if (bits & 2) {
        if (row < 5) return row + 1;
        return bits & 4 ? row : row - 1;
    }
    if (row >= 3) return row - 1;
    return bits & 4 ? row : row + 1;
}

/* updateDamageBarHUD: lengthen the crack until it shows all of the damage. */
static void grow_crack(game_state *g)
{
    int row, colour, x;

    while (g->targetDamageLevel > g->accumulatedCarDamage) {
        g->accumulatedCarDamage++;
        row = g->damageBarVerticalOffset;
        if (!(g->accumulatedCarDamage & 1)) row = next_crack_row(g, row);
        colour = row > g->damageBarVerticalOffset ? 0x0c : 0x0b;
        g->damageBarVerticalOffset = row;
        if (g->accumulatedCarDamage >= MOST_DAMAGE) {
            g->accumulatedCarDamage--;
            wreck_car(g);
            return;
        }
        x = BAR_LEFT + g->accumulatedCarDamage;
        if (damage_bar_solid(g, x, row & 7)) {
            draw_crack(g, x, row & 7, colour);
            continue;
        }
        /* A hole: the crack crosses it, which adds to the damage. */
        g->targetDamageLevel = LOW(g->targetDamageLevel + 1);
        if (!g->targetDamageLevel) {
            wreck_car(g);
            return;
        }
        g->accumulatedForce[0] = g->accumulatedForce[1] = g->accumulatedForce[2] = g->targetDamageLevel;
    }
}

static void creak(game_state *g)
{
    int volume;

    if (g->creakingSoundCooldownTimer) return;
    volume = HIGH(g->maxCompressionVelocity);
    if (volume < 7) volume = 7;
    volume = LOW(volume << 2);
    g->audioSample4Volume = volume < 0x40 ? volume : 0x40;
    g->creakingSoundCooldownTimer = CREAK_COOLDOWN;
    play_sample(g, SAMPLE_CREAK);
}

/* updateDamageAndTimers */
void update_damage(game_state *g)
{
    int timer;

    if (g->damageAccumulationActive) {
        g->targetDamageLevel = (((g->accumulatedForce[0] + g->accumulatedForce[1]) >> 1) + g->accumulatedForce[2]) >> 1;
        grow_crack(g);
    }
    timer = g->majorImpactCooldownTimer;
    if (timer) {
        g->majorImpactCooldownTimer = timer > g->framesSinceCopperlistUpdate ? timer - g->framesSinceCopperlistUpdate : 0;
        if (timer == IMPACT_COOLDOWN) draw_hole(g, g->holeRenderingPosition, 0);
        else if (!g->damageAccumulationActive) return;
        creak(g);
    } else {
        if (!g->damageAccumulationActive) return;
        if (g->maxCompressionVelocity >= HOLE_VELOCITY && g->holeRenderingPosition) {
            g->holeRenderingPosition--;
            draw_hole(g, g->holeRenderingPosition, 1);
            g->majorImpactCooldownTimer = IMPACT_COOLDOWN;
            play_sample(g, SAMPLE_HOLE);
        } else {
            creak(g);
        }
    }
    g->damageAccumulationActive = 0;
}

/* Packed decimal sum of two bytes; carry goes in and out, as with ABCD. */
static int add_decimal(int a, int b, int *carry)
{
    int sum;

    sum = (a & 15) + (b & 15) + *carry;
    if (sum > 9) sum += 6;
    sum += (a & 0xf0) + (b & 0xf0);
    *carry = sum > 0x9f;
    return LOW(*carry ? sum + 0x60 : sum);
}

/* compareAndCopyPlayerStats: copy a time if it is faster; returns 1 if it is. */
static int keep_faster(game_state *g, int from, int to)
{
    int difference;

    difference = g->lapMinutes[from] - g->lapMinutes[to];
    if (!difference) difference = g->lapSeconds[from] - g->lapSeconds[to];
    if (!difference) difference = g->lapHundredths[from] - g->lapHundredths[to];
    if (difference >= 0) return 0;
    g->lapMinutes[to] = g->lapMinutes[from];
    g->lapSeconds[to] = g->lapSeconds[from];
    g->lapHundredths[to] = g->lapHundredths[from];
    return 1;
}

/* addLapTimesBCD */
static void add_time(game_state *g, int from, int to)
{
    int carry, seconds;

    carry = 0;
    g->lapHundredths[to] = add_decimal(g->lapHundredths[from], g->lapHundredths[to], &carry);
    seconds = add_decimal(g->lapSeconds[from], g->lapSeconds[to], &carry);
    if (carry || seconds >= 0x60) {
        seconds += carry ? 0x40 : -0x60;
        carry = 1;
    }
    g->lapSeconds[to] = seconds;
    g->lapMinutes[to] = add_decimal(g->lapMinutes[from], g->lapMinutes[to], &carry);
}

/* copyPlayerNameToMenu */
static void copy_name(game_state *g, int *to)
{
    int i;

    for (i = 0; i < 12; i++) to[i] = g->playerNames[g->currentPlayerID * 16 + i];
}

/* updateRaceRecords, for the lap that the player has just finished. */
static void update_records(game_state *g)
{
    int total;

    if (keep_faster(g, PLAYER, BEST_LAP)) g->bestLapRecordHolder = g->currentPlayerID;
    if (keep_faster(g, PLAYER, LAP_RECORD)) {
        copy_name(g, g->lapRecordName);
        g->displayFlags |= 0x41;
    }
    keep_faster(g, PLAYER, g->currentPlayerID);
    total = g->currentPlayerID + TOTALS;
    add_time(g, PLAYER, total);
    if (g->lapCounter[PLAYER] != LAPS) return;
    if (keep_faster(g, total, BEST_RACE)) g->bestRaceRecordHolder = g->currentPlayerID;
    if (keep_faster(g, total, RACE_RECORD)) {
        copy_name(g, g->raceRecordName);
        g->displayFlags |= 0x81;
    }
}

/* incrementLapTimeBCD */
static void add_to_lap(game_state *g, int car, int hundredths)
{
    int carry, minutes;

    carry = 0;
    g->lapHundredths[car] = add_decimal(g->lapHundredths[car], hundredths, &carry);
    if (!carry) return;
    g->lapSeconds[car] = add_decimal(g->lapSeconds[car], 0, &carry);
    if (g->lapSeconds[car] >= 0x60) {
        g->lapSeconds[car] = 0;
        carry = 1;
        minutes = add_decimal(g->lapMinutes[car], 0, &carry);
        if (minutes < 10) g->lapMinutes[car] = minutes;
    }
    if (car == PLAYER && !g->lapTimeDisplayDuration && g->lapCounter[PLAYER]) draw_lap_time(g, PLAYER, 2, 0);
}

/* updateLapTimer */
static void update_lap_timer(game_state *g, int car)
{
    int time, carry, i;

    if (g->frameThrottleFlag) return;
    time = TICK;
    carry = 0;
    for (i = 1; i < g->framesSinceCopperlistUpdate; i++) time = add_decimal(time, TICK, &carry);
    add_to_lap(g, car, time);
}

/* updateOpponentLapTime: hundredths for the part of a step past the line. */
static void add_part_of_step(game_state *g, int car)
{
    int progress, time;

    progress = car == PLAYER ? g->trackProgressionByte : g->opponentSubSegmentProgress;
    if (HIGH(progress)) return;
    time = (LOW(progress) ^ 0xff) * 13 >> 8;
    add_to_lap(g, car, time < 10 ? time : time + 6);
}

/* handleLapCompletionTiming */
static void show_fastest_lap(game_state *g)
{
    draw_icon(g, g->raceWinnerBits ? ICON_LAP_OPPONENT : ICON_LAP_PLAYER);
    draw_lap_time(g, FASTEST_LAP, 3, 1);
}

/* checkLapCompletion */
static void check_lap(game_state *g, int car)
{
    int segment;

    if (car == PLAYER && g->offTrackStateFlags & 0x40) return;
    segment = car == PLAYER ? g->playerSegmentIndex : g->opponentSegmentIndex;
    if (NEGATIVE(g->lapCrossingDetectionFlag[car])) {
        if (segment == g->finishLineSegmentIndex) g->lapCrossingDetectionFlag[car] = 0;
        return;
    }
    if (segment != g->lapLineSegment) return;
    g->lapCrossingDetectionFlag[car] = 0x80;
    g->lapCounter[car] = LOW(g->lapCounter[car] + 1);
    if (g->lapCounter[car] != 1) add_part_of_step(g, car);
    if (car == PLAYER) {
        if (g->lapCounter[PLAYER] != 1) {
            update_records(g);
            g->lapTimeDisplayDuration = LAP_TIME_SHOWN;
            draw_lap_time(g, PLAYER, 2, 1);
        }
        draw_lap_number(g, g->lapCounter[PLAYER]);
    }
    if (g->lapCounter[car] != 1 && keep_faster(g, car, FASTEST_LAP)) {
        g->raceWinnerBits = car == PLAYER ? 0 : 0x40;
        if (g->raceWinnerBits) {
            g->lapTimeDisplayDuration = 0;
            show_fastest_lap(g);
        }
    }
    g->lapMinutes[car] = g->lapSeconds[car] = g->lapHundredths[car] = 0;
}

/* checkForTieCondition: an exact tie goes to the opponent */
static int opponent_leads(game_state *g)
{
    int player, opponent, lead;

    lead = (int8_t) (g->lapCounter[OPPONENT] - g->lapCounter[PLAYER]);
    if (lead) return lead > 0;
    player = g->playerSegmentIndex - g->lapLineSegment;
    if (player < 0) player += g->numTrackSegments;
    opponent = g->opponentSegmentIndex - g->lapLineSegment;
    if (opponent < 0) opponent += g->numTrackSegments;
    lead = (int8_t) (opponent - player);
    if (lead) return lead > 0;
    return g->playerDistanceDifference >= 0;
}

/* checkRaceCompletion */
static void check_race(game_state *g)
{
    int car, message;

    for (car = OPPONENT; car >= PLAYER; car--) {
        if (!g->raceCompletionState && g->lapCounter[car] == g->maxLapsForRace) {
            g->raceCompletionState = g->maxLapsForRace;
            if (!g->blinkCountdownTimer) g->blinkCountdownTimer = 44;
            if (opponent_leads(g)) {
                draw_icon(g, ICON_LEADER_OPPONENT);
                g->raceOutcomeFlags = 0x80;
                message = MESSAGE_LOST;
            } else {
                draw_icon(g, ICON_LEADER_PLAYER);
                message = NEGATIVE(g->selectedTrackInDivision) ? MESSAGE_WON : MESSAGE_FINISHED;
            }
            show_message(g, message, 4);
        }
        g->raceOutcomeFlags = (g->raceOutcomeFlags & 0xbf) | g->raceWinnerBits;
    }
}

/* updateBlinkCountdownTimer: from a wreck or a finish to the end of the race. */
static void update_countdown(game_state *g)
{
    if (!g->blinkCountdownTimer) return;
    if (!NEGATIVE(g->blinkCountdownTimer)) {
        g->blinkFlag = g->blinkCountdownTimer >> 2 & 1;
        /* Wait near the end for the car to come down. */
        if (!g->raceStartTimer && !g->wheelMovementActive && g->blinkCountdownTimer < 6) return;
        if (NEGATIVE(g->frameThrottleFlag)) return;
        g->blinkCountdownTimer--;
        if (g->blinkCountdownTimer) return;
    }
    g->frameBufferSyncMask = 0x80;
    g->blinkCountdownTimer = 0x80;
}

/* updateFrameThrottlingAndTimers */
void update_timers(game_state *g)
{
    g->frameThrottleAccumulator += TIMESTEP;
    g->frameThrottleFlag = g->frameThrottleAccumulator > 0xff ? 0 : 0xff;
    g->frameThrottleAccumulator = LOW(g->frameThrottleAccumulator);
    if (g->lapTimeDisplayDuration > g->framesSinceCopperlistUpdate) {
        g->lapTimeDisplayDuration -= g->framesSinceCopperlistUpdate;
    } else if (g->lapTimeDisplayDuration) {
        g->lapTimeDisplayDuration = 0;
        show_fastest_lap(g);
    }
    if (NEGATIVE(g->selectedTrackInDivision)) {
        update_lap_timer(g, OPPONENT);
        check_lap(g, OPPONENT);
    }
    update_lap_timer(g, PLAYER);
    check_lap(g, PLAYER);
    check_race(g);
    if (NEGATIVE(g->raceCompletionCheckFlag)) update_countdown(g);
    update_countdown(g);
}

/* The first part of the main loop's checks, up to lbC04EE34. */
int race_over(game_state *g)
{
    if (!NEGATIVE(g->frameBufferSyncMask & g->frameBufferToggle) || g->lapTimeDisplayDuration) return 0;
    if (!g->raceStartTimer && !g->wheelMovementActive) return 0;
    g->frameProcessingFlag = 0;
    if (!g->raceCompletionState) {
        draw_icon(g, ICON_LAP_OPPONENT);
        g->raceOutcomeFlags = 0xc0;
    }
    return 1;
}

/* continueGameLoop, for a car that has come off the track and landed. */
int car_needs_replacing(game_state *g)
{
    int height, timer;

    if (g->raceStartTimer || !NEGATIVE(g->offTrackStateFlags) || !g->wheelMovementActive) return 0;
    height = HIGH(g->carHeightPosition);
    if (NEGATIVE(height) || height < 2) g->raceCompletionCheckFlag = g->offTrackStateFlags;
    timer = LOW(g->restartTimerCountdown - g->framesSinceCopperlistUpdate);
    if (!NEGATIVE(timer)) {
        g->restartTimerCountdown = timer;
        return 0;
    }
    return !g->blinkCountdownTimer;
}

static int to_decimal(int v)
{
    return v / 10 % 10 << 4 | v % 10;
}

/* loadPlayerConfiguration, without the hardware and the line buffer */
void prepare_race(game_state *g)
{
    const uint8_t *p;
    int            i;

    /* From playerContextValues up to segmentProcessedFlags. */
#define CLEAR(kind, name, offset, count) \
    if (offset >= 0x0d3f8 && offset < 0x0d6d0) \
        for (i = 0; i < count; i++) ((int *) &g->name)[i] = 0;
    STATE(CLEAR)

    p = game_data + LEAGUE_VALUES + g->currentPlayerContext;
    g->gasInputIntensityValue = p[2];
    g->gasInputAccumulatorValue = p[3];
    g->aiBaseSpeedHigh = p[4];
    g->aiBaseSpeedLow = p[5];
    g->fuelConsumptionRate = p[6];
    g->trackWidthMultiplier = p[9];
    g->previousSpeedBarLength = 0x7f;
    g->wheelBaseHeight = 0xba;
    for (i = 0; i < 3; i++) g->lapMinutes[i] = 9;
    i = TOTALS + g->currentPlayerID;
    g->lapMinutes[i] = g->lapSeconds[i] = g->lapHundredths[i] = 0;
    clear_segment_flags(g);
    calculate_matrices(g);
    g->viewportCenterY = 0x400;
    g->maxLapsForRace = LAPS;
    g->random.high = (g->savedRandomSeed1 & ~0xffu) | 0x3b;
    g->random.low = g->savedRandomSeed3;
    g->boostFuelLevel = g->maxBoostFuel = to_decimal(g->trackMetadataBuffer[g->currentPlayerContext ? 3 : 2]);
    g->savedHoleRenderingPosition = g->holeRenderingPosition;
}
