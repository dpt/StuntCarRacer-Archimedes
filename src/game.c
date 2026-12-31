/*
 * The race's main loop. Comments name the original routines. The original
 * draws in its hidden picture, then swaps; so does this.
 */
#include "game.h"
#include "cockpit.h"
#include "display.h"
#include "input.h"
#include "opponent.h"
#include "paint.h"
#include "panel.h"
#include "physics.h"
#include "picture.h"
#include "position.h"
#include "race.h"
#include "scene.h"
#include "state.h"
#include "track.h"

#define MESSAGE_PANEL   0x33            /* a graphic */
#define MESSAGE_FIRE    0x3c            /* PRESS FIRE */
#define MESSAGE_PAUSED  0x4c
#define NEW_HOLE_TIME   0xff            /* MAJOR_IMPACT_COOLDOWN_TIME */
#define TOTALS          12              /* as in race.c */
#define LAPS            4

int shown_screen(game_state *g)
{
    return g->frameBufferToggle ? 1 : 0;
}

static uint32_t *hidden(game_state *g)
{
    return g->screen[!shown_screen(g)];
}

/* swapDisplayBuffers */
static void swap(game_state *g)
{
    g->frameBufferToggle ^= 0x80;
}

/* processGameFrame */
static void process_frame(game_state *g)
{
    uint32_t *screen;

    calculate_camera_transform(g);
    update_opponent(g, locate_player(g));
    if (g->framesToProcess) return;
    screen = hidden(g);
    build_scene(g);
    paint_scene(g, screen + VIEW_Y * ROW_WORDS + VIEW_X / 8);
    draw_cockpit(g, screen);
    draw_wheel_sprites(g, screen);
}

static void count_frame(game_state *g)
{
    g->frameCounter = LOW(g->frameCounter - 1);
}

/*
 * initializeGameSystemsAndMainLoop. When this puts the car back during a race,
 * framesToProcess is not 0, so the original too shows the old pictures again.
 */
static void place_car(game_state *g, int segment)
{
    place_player(g, segment);
    update_suspension(g);
    clear_dust(g);
    process_frame(g);
    update_timers(g);
    count_frame(g);
    swap(g);
    update_game_physics(g);
    process_frame(g);
    update_timers(g);
    count_frame(g);
    draw_speed(g);
    swap(g);
    g->frameProcessingFlag = 0x80;
    play_sample(g, SAMPLE_ENGINE);
    update_engine_pitch(g);
}

/* From runTrackPreviewScreen */
void prepare_track(game_state *g)
{
    prepare_race(g);
    load_track(g);
    build_segment_grid(g);
    animate_drawbridge(g);
    build_far_points(g);
}

/* runMainGame */
void start_race(game_state *g)
{
    prepare_race(g);
    draw_panel(g);
    g->opponentSegmentIndex = g->playerSpawnSegment;
    g->opponentSubSegmentProgress = 0x400 | LOW(g->opponentSubSegmentProgress);
    g->opponentLateralPosition = 0x4c;
    place_opponent(g);
    place_car(g, g->playerSpawnSegment);
}

/* mainGameLoop, but starting with the end of the last time round */
int race_picture(game_state *g, int time)
{
    int is_over;

    g->framesSinceCopperlistUpdate = time;
    if (car_needs_replacing(g)) place_car(g, g->lastValidSegmentIndex);
    count_frame(g);
    for (g->framesToProcess = time - 1; g->framesToProcess >= 0; g->framesToProcess--) {
        next_random(&g->random);        /* readControllerInput */
        process_player_input(g);
        update_game_physics(g);
        update_engine_pitch(g);
        process_frame(g);
    }
    g->framesToProcess = LOW(g->framesToProcess);
    animate_drawbridge(g);
    draw_speed(g);
    update_damage(g);
    update_timers(g);
    draw_distance(g);
    is_over = race_over(g);
    if (is_over) {
        draw_placed(hidden(g), MESSAGE_PANEL);
        g->gameMessageActiveFlag = 0x80;
        g->gameMessageIndex = MESSAGE_FIRE;
        g->gameMessageMode = 4;
        draw_message(g, hidden(g));
        g->enginePitchDelta = -8;
        g->wheelSpeed = LOW(g->wheelSpeed);
        if (g->majorImpactCooldownTimer == NEW_HOLE_TIME && g->holeRenderingPosition)
            draw_hole(g, g->holeRenderingPosition, 0);
    }
    swap(g);
    return is_over;
}

/* From lbC04EF74. The damage from a race in the league stays until the season ends. */
void end_race(game_state *g)
{
    int slot;

    if (!NEGATIVE(g->selectedTrackInDivision) || g->additionalPlayerCount) {
        if (NEGATIVE(g->selectedTrackInDivision)) {
            g->playerHolePositions[g->currentPlayerID] = g->holeRenderingPosition;
            slot = TOTALS + g->currentPlayerID;
            if (g->lapCounter[0] != LAPS) g->lapMinutes[slot] = g->lapSeconds[slot] = g->lapHundredths[slot] = 0;
        }
        g->holeRenderingPosition = g->savedHoleRenderingPosition;
    }
    g->savedRandomSeed1 = g->random.high;
    g->savedRandomSeed3 = g->random.low;
}

/* From verticalBlank */
void race_tick(game_state *g)
{
    int pitch;

    if (g->creakingSoundCooldownTimer) g->creakingSoundCooldownTimer--;
    turn_wheels(g);
    pitch = W(g->enginePitchAccumulator + g->enginePitchDelta);
    g->enginePitchAccumulator = pitch < 0 ? 0 : pitch;
}

/* handlePause */
void show_pause(game_state *g)
{
    int index, mode, is_active;

    is_active = g->gameMessageActiveFlag;
    index = g->gameMessageIndex;
    mode = g->gameMessageMode;
    g->enginePitchDelta = 0;
    g->gameMessageActiveFlag = 0x80;
    g->gameMessageIndex = MESSAGE_PAUSED;
    g->gameMessageMode = 2;
    draw_placed(g->screen[shown_screen(g)], MESSAGE_PANEL);
    draw_message(g, g->screen[shown_screen(g)]);
    g->gameMessageActiveFlag = is_active;
    g->gameMessageIndex = index;
    g->gameMessageMode = mode;
}
