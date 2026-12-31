/*
 * The player's controls: steering, engine, brakes and boost, and the pitch of
 * the engine. The host puts the controls in inputStateFlags. It must also step
 * the random numbers once each time, as readControllerInput does.
 *
 * Comments name the original routines.
 */
#include "display.h"
#include "input.h"
#include "state.h"

#define TOP_SPEED      0x78     /* high byte of the forward velocity */
#define STEER          0x0f
#define BRAKING        0x10
#define IDLE_PITCH     0x0580
#define LOWEST_PITCH   0x00c0
#define REVVING        0x9000   /* the engine's speed while the car hangs */

/* updateBoostFuelDisplay, without the drawing. The level is packed decimal. */
static void use_boost(game_state *g)
{
    int level;

    if (g->infinite_boost) return;
    level = g->boostFuelLevel - (g->boostFuelLevel & 15 ? 1 : 7);
    g->boostFuelLevel = level < g->maxBoostFuel ? level : g->maxBoostFuel;
}

/* updateTurboBoostSystem: boost doubles the engine's force. */
static void update_boost(game_state *g)
{
    g->boostActiveFlag = 0;
    if (g->raceActiveFlag || HIGH(g->trackOffsetAdjustment)) return;
    if (!NEGATIVE(g->accelerationStateFlag)
        && !(g->inputStateFlags & (INPUT_ACCELERATE | INPUT_BRAKE))) return;
    if (!g->boostFuelLevel) return;
    if (!NEGATIVE(g->frameThrottleFlag)) {
        g->fuelConsumptionTimer = LOW(g->fuelConsumptionTimer - 1);
        if (NEGATIVE(g->fuelConsumptionTimer)) {
            g->fuelConsumptionTimer = g->fuelConsumptionRate;
            use_boost(g);
            draw_fuel(g);
        }
    }
    g->boostActiveFlag = 0x80;
    g->gasOutputAccumulatorValue = W(g->gasOutputAccumulatorValue * 2);
}

/* processPlayerInput, after readControllerInput */
void process_player_input(game_state *g)
{
    int steering, pedals, force;

    steering = g->wheelMovementActive;
    if (steering) steering = g->raceStartTimer;
    if (g->wheelMovementActive && !steering) {
        steering = g->inputStateFlags & (INPUT_LEFT | INPUT_RIGHT);
        if (steering) steering = steering == INPUT_LEFT ? LOW(-STEER) : STEER;
    }
    g->steeringInputDirection = steering;
    g->raceActiveFlag = ~g->inputStateFlags & INPUT_BOOST;    /* 0 while boosting */

    force = 0;
    if (HIGH(g->carLocalVelocity[Z]) >= 0x80 || HIGH(g->carLocalVelocity[Z]) < TOP_SPEED) {
        pedals = g->inputStateFlags & (INPUT_ACCELERATE | INPUT_BRAKE);
        if (!g->raceStartTimer && !HIGH(g->trackOffsetAdjustment)) {
            /* The engine keeps pulling until the player brakes. */
            if (pedals == INPUT_ACCELERATE || (!pedals && NEGATIVE(g->accelerationStateFlag))) {
                force = W(g->gasInputAccumulatorValue << 8 | g->gasInputIntensityValue);
                g->accelerationStateFlag = 0x80;
            } else if (pedals) {
                force = W(0xff00 | BRAKING);
                g->accelerationStateFlag = 0;
            }
        }
    }
    g->gasOutputAccumulatorValue = force;
    update_boost(g);
}

/* updateEngineAudioPitch: move the pitch towards one that suits the speed. */
void update_engine_pitch(game_state *g)
{
    int target, delta, fall;

    if (g->wheelMovementActive)
        target = absolute(g->carLocalVelocity[Z] & ~15);
    else
        target = g->inputStateFlags & (INPUT_ACCELERATE | INPUT_BRAKE) ? REVVING : 0;
    target = ((target + IDLE_PITCH) & 0xffff) >> 3;
    delta = 2;
    if (g->enginePitchAccumulator >= LOWEST_PITCH) delta = (target - g->enginePitchAccumulator) >> 3;
    fall = g->wheelMovementActive ? -0x100 : -0x20;
    if (delta > 0x100) delta = 0x100;
    if (delta < fall) delta = fall;
    g->enginePitchDelta = delta;
    next_random(&g->random);
}
