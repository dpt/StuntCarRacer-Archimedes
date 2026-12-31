/*
 * The damage bar and the instruments. Comments name the original routines.
 */
#include "panel.h"
#include "display.h"
#include "picture.h"
#include "race.h"
#include "state.h"

#define EXISTING_HOLE 0x17              /* graphics; the next one is for odd places */
#define NEW_HOLE      0x19
#define UNDAMAGED     0x1b
#define HOLES         10
#define SPEED_X       96
#define SPEED_Y       174
#define SPEED_WIDTH   128
#define ICON_Y        190
#define TEXT_Y        178               /* the lap number, boost and lap time */
#define LOWER_Y       188               /* the distance and fastest lap */
#define CELL          14                /* the colour behind the text */

static void put_character(game_state *g, int x, int y, int c, int is_solid)
{
    int i;

    for (i = 0; i < 2; i++) {
        if (is_solid) fill_box(g->screen[i], x, y, 7, 8, CELL);
        draw_character(g->screen[i], x, y, c, 0);
    }
}

static void put_digit(game_state *g, int x, int y, int digit)
{
    put_character(g, x, y, '0' + digit, 1);
}

static void fill(game_state *g, int x, int y, int width, int height, int colour)
{
    fill_box(g->screen[0], x, y, width, height, colour);
    fill_box(g->screen[1], x, y, width, height, colour);
}

/* ---- The damage bar ---- */

int damage_bar_solid(game_state *g, int x, int y)
{
    return g->screen[0][y * ROW_WORDS + (x >> 3)] >> (x & 7) * 4 & 15;
}

void draw_crack(game_state *g, int x, int y, int colour)
{
    /* The original writes above the screen, which does not show. */
    if (y >= 1) fill(g, x, y - 1, 1, 2, 0);
    else fill(g, x, y, 1, 1, 0);
    if (y >= 2) fill(g, x, y - 2, 1, 1, colour);
}

/* renderDamageBarSegment: each is 24 pixels wide, so half start in mid-word. */
static void draw_segment(game_state *g, int position, int graphic)
{
    int place;

    place = position * 3 + 6;
    graphic += place & 1;
    draw_fixed(g->screen[0], graphic, (place >> 1) * 16, 0);
    draw_fixed(g->screen[1], graphic, (place >> 1) * 16, 0);
}

void draw_hole(game_state *g, int position, int is_new)
{
    draw_segment(g, position, is_new ? NEW_HOLE : EXISTING_HOLE);
}

/* ---- The instruments ---- */

/* renderCarIcon. Version 1.1 for the hard disk draws these where nothing shows them. */
void draw_icon(game_state *g, int icon)
{
    int x;

    x = icon >= ICON_LAP_PLAYER ? 208 : 96;
    draw_fixed(g->screen[0], icon, x, ICON_Y);
    draw_fixed(g->screen[1], icon, x, ICON_Y);
}

void draw_lap_number(game_state *g, int lap)
{
    put_digit(g, 45, TEXT_Y, lap);
}

/* updateBoostFuelDisplay */
void draw_fuel(game_state *g)
{
    put_digit(g, 68, TEXT_Y, g->boostFuelLevel >> 4);
    put_digit(g, 76, TEXT_Y, g->boostFuelLevel & 15);
}

/* renderLapTimeDisplay */
void draw_lap_time(game_state *g, int slot, int row, int hundredths)
{
    int y;

    y = row & 1 ? LOWER_Y : TEXT_Y;
    put_character(g, 243, y, ':', 0);
    put_character(g, 261, y - 2, '.', 0);
    put_digit(g, 237, y, g->lapMinutes[slot] & 15);
    put_digit(g, 248, y, g->lapSeconds[slot] >> 4);
    put_digit(g, 255, y, g->lapSeconds[slot] & 15);
    put_character(g, 266, y, hundredths ? '0' + (g->lapHundredths[slot] >> 4) : ' ', 1);
    put_character(g, 273, y, hundredths ? '0' + (g->lapHundredths[slot] & 15) : ' ', 1);
}

/* renderDistanceDisplay */
void draw_distance(game_state *g)
{
    int distance;

    if (g->frameCounter & 3) return;
    distance = g->opponentDistance & 0xffff;
    distance = W(((distance + (distance >> 2)) & 0xffff) >> 2);
    put_character(g, 44, LOWER_Y, NEGATIVE(g->opponentAheadFlag) ? '-' : ' ', 1);
    put_digit(g, 52, LOWER_Y, distance / 1000);
    put_digit(g, 60, LOWER_Y, distance / 100 % 10);
    put_digit(g, 68, LOWER_Y, distance / 10 % 10);
    put_digit(g, 76, LOWER_Y, distance % 10);
    if (!g->raceCompletionState) draw_icon(g, opponent_leads(g) ? ICON_LEADER_OPPONENT : ICON_LEADER_PLAYER);
}

/* updateSpeedometerBar: draw only what changes. */
void draw_speed(game_state *g)
{
    int length, old;

    length = W(g->carLocalVelocity[Z] - 0x1100);
    if (length < 0) length = 0;
    length = (unsigned) length * 0xb700 >> 23;
    if (length >= SPEED_WIDTH) length -= SPEED_WIDTH;
    old = g->previousSpeedBarLength;
    if (length > old) fill(g, SPEED_X + old + 1, SPEED_Y, length - old, 2, 3);
    if (length < old) fill(g, SPEED_X + length + 1, SPEED_Y, old - length, 2, 0);
    g->previousSpeedBarLength = length;
}

/* From runMainGame, with setupDamageBar and displayHUDText */
void draw_panel(game_state *g)
{
    int i;

    draw_background(g->screen[0]);
    draw_background(g->screen[1]);
    if (g->additionalPlayerCount) g->holeRenderingPosition = g->playerHolePositions[g->currentPlayerID];
    for (i = HOLES - 1; i >= 0; i--) draw_segment(g, i, i < g->holeRenderingPosition ? UNDAMAGED : EXISTING_HOLE);
    put_character(g, 37, TEXT_Y, 'L', 1);
    put_character(g, 60, TEXT_Y, 'B', 1);
    draw_icon(g, ICON_LEADER_OPPONENT);
    draw_icon(g, ICON_LAP_OPPONENT);
}
