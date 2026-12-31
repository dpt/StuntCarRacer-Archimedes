/*
 * A small host for the Mac: play a race without the menus, in silence.
 *
 * Usage: stuntcar [practice] [super]
 *
 * It reads data/game.decrypted. Before a race, up and down choose the track,
 * left and right turn it and space starts. In a race the arrow keys drive,
 * space is boost and P pauses. Escape goes back.
 *
 * ponytail: no menus or sound yet; they come with plan steps 6 and 7.
 */
#include <stdlib.h>
#include <SDL3/SDL.h>
#include "../src/game.h"
#include "../src/input.h"
#include "../src/picture.h"
#include "../src/preview.h"
#include "../src/track.h"

#define DATA_FILE    "data/game.decrypted"
#define DATA_SIZE    408540
#define TRACKS       8
#define OPPONENTS    11
#define SUPER_LEAGUE 11                 /* currentPlayerContext */
#define FIRST_HOLE   10                 /* holeRenderingPosition with no damage */
#define TICK         20                 /* milliseconds */
#define MOST_TICKS   12                 /* in one picture; if slower than this, the race slows too */
#define SCALE        3
#define HEIGHT       213                /* of 200 lines on a PAL television, in pixels as wide as they are high */

static game_state     game;
static uint32_t       pictures[2][PICTURE_HEIGHT * ROW_WORDS];
static SDL_Renderer  *renderer;
static SDL_Texture   *texture;

/* ponytail: silent until there is a mixer */
void play_sample(game_state *g, int number)
{
    (void) g;
    (void) number;
}

static void fail(const char *what)
{
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Stunt Car Racer", what, NULL);
    SDL_Log("%s: %s", what, SDL_GetError());
    SDL_Quit();
    exit(1);
}

/* The next key pressed, or 0. */
static int key_pressed(void)
{
    SDL_Event event;

    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_EVENT_QUIT) {
            SDL_Quit();
            exit(0);
        }
        if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat) return event.key.scancode;
    }
    return 0;
}

static int wait_for_key(void)
{
    int key;

    while (!(key = key_pressed())) SDL_WaitEvent(NULL);
    return key;
}

static void show(const uint32_t *screen, int palette)
{
    uint32_t       colours[16], *row;
    const uint8_t *p;
    void          *pixels;
    int            i, x, y, gun, pitch, value;

    for (i = 0; i < 16; i++) {
        p = game_data + palette + i * 2;
        value = p[0] << 8 | p[1];
        colours[i] = 0xff;
        for (gun = 8; gun >= 0; gun -= 4) {
            x = value >> gun & 7;
            colours[i] = colours[i] << 8 | (x ? x * 2 + 1 : 0) * 0x11;
        }
    }
    if (!SDL_LockTexture(texture, NULL, &pixels, &pitch)) fail("Cannot draw");
    for (y = 0; y < PICTURE_HEIGHT; y++) {
        row = (uint32_t *) ((uint8_t *) pixels + y * pitch);
        for (x = 0; x < ROW_WORDS * 8; x++)
            row[x] = colours[screen[y * ROW_WORDS + (x >> 3)] >> (x & 7) * 4 & 15];
    }
    SDL_UnlockTexture(texture);
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    SDL_RenderTexture(renderer, texture, NULL, NULL);
    SDL_RenderPresent(renderer);
}

/* Returns 0 if the player wants to leave. */
static int choose_track(game_state *g)
{
    uint32_t *screen;
    int       key, side;

    side = 0;
    screen = g->screen[shown_screen(g)];
    for (;;) {
        prepare_track(g);
        draw_preview(g, screen, side);
        show(screen, PREVIEW_PALETTE);
        key = wait_for_key();
        if (key == SDL_SCANCODE_ESCAPE) return 0;
        if (key == SDL_SCANCODE_SPACE) return 1;
        if (key == SDL_SCANCODE_LEFT) side = (side + 1) & 3;
        if (key == SDL_SCANCODE_RIGHT) side = (side - 1) & 3;
        if (key == SDL_SCANCODE_UP) g->currentTrackID = (g->currentTrackID + 1) % TRACKS;
        if (key == SDL_SCANCODE_DOWN) g->currentTrackID = (g->currentTrackID + TRACKS - 1) % TRACKS;
    }
}

static int controls(void)
{
    const bool *is_down;

    is_down = SDL_GetKeyboardState(NULL);
    return (is_down[SDL_SCANCODE_UP] ? INPUT_ACCELERATE : 0)
         | (is_down[SDL_SCANCODE_DOWN] ? INPUT_BRAKE : 0)
         | (is_down[SDL_SCANCODE_LEFT] ? INPUT_LEFT : 0)
         | (is_down[SDL_SCANCODE_RIGHT] ? INPUT_RIGHT : 0)
         | (is_down[SDL_SCANCODE_SPACE] ? INPUT_BOOST : 0);
}

static void race(game_state *g)
{
    Uint64 shown_at;
    int    i, key, ticks, is_over;

    start_race(g);
    show(g->screen[shown_screen(g)], RACE_PALETTE);
    shown_at = SDL_GetTicks();
    do {
        while ((ticks = (SDL_GetTicks() - shown_at) / TICK) < 1) SDL_Delay(1);
        shown_at += ticks * TICK;
        ticks = SDL_min(ticks, MOST_TICKS);
        key = key_pressed();
        if (key == SDL_SCANCODE_ESCAPE) break;
        if (key == SDL_SCANCODE_P) {
            show_pause(g);
            show(g->screen[shown_screen(g)], RACE_PALETTE);
            while (wait_for_key() != SDL_SCANCODE_P) ;
            shown_at = SDL_GetTicks();
        }
        for (i = 0; i < ticks; i++) race_tick(g);
        g->inputStateFlags = controls();
        is_over = race_picture(g, ticks);
        show(g->screen[shown_screen(g)], RACE_PALETTE);
        if (is_over) while ((key = wait_for_key()) != SDL_SCANCODE_SPACE && key != SDL_SCANCODE_ESCAPE) ;
    } while (!is_over);
    end_race(g);
}

int main(int argc, char **argv)
{
    SDL_Window *window;
    game_state *g;
    size_t      size;
    int         i;

    g = &game;
    if (!SDL_Init(SDL_INIT_VIDEO)) fail("Cannot start SDL");
    game_data = SDL_LoadFile(DATA_FILE, &size);
    if (!game_data || size != DATA_SIZE) fail("Cannot read " DATA_FILE ". Run this from the project's folder; README.md says how to make the file.");
    maths_init(game_data);
    load_graphics();
    init_game(g);
    g->screen[0] = pictures[0];
    g->screen[1] = pictures[1];
    g->holeRenderingPosition = FIRST_HOLE;
    g->savedRandomSeed1 = SDL_rand_bits();
    g->selectedTrackInDivision = 0x80;          /* a race against an opponent */
    for (i = 1; i < argc; i++) {
        if (!SDL_strcmp(argv[i], "practice")) g->selectedTrackInDivision = 0;
        else if (!SDL_strcmp(argv[i], "super")) g->currentPlayerContext = SUPER_LEAGUE;
        else {
            SDL_Log("Usage: %s [practice] [super]", argv[0]);
            return 2;
        }
    }

    if (!SDL_CreateWindowAndRenderer("Stunt Car Racer", ROW_WORDS * 8 * SCALE, HEIGHT * SCALE, SDL_WINDOW_RESIZABLE,
                                     &window, &renderer)) fail("Cannot open a window");
    SDL_SetRenderLogicalPresentation(renderer, ROW_WORDS * 8 * SCALE, HEIGHT * SCALE, SDL_LOGICAL_PRESENTATION_LETTERBOX);
    texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING,
                                ROW_WORDS * 8, PICTURE_HEIGHT);
    if (!texture) fail("Cannot make a texture");
    SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST);
    while (choose_track(g)) {
        g->opponentID = SDL_rand(OPPONENTS);
        race(g);
    }
    SDL_Quit();
    return 0;
}
