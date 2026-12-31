#include "picture.h"
#include "scene.h"
#include "state.h"

#define SHEET_IMAGE  0x5beb6            /* 16 pixels at a time, a word from each plane */
#define PARAMETERS   0x5ba6c            /* graphicsRenderingParameters */
#define FONT         0x11782            /* primaryFontBitmapData, from the space */

#define CHARACTERS   96

#define GRAPHICS     0x34
#define FIRST_OF_BACKGROUND 0x0a        /* these five come from the background */
#define LAST_OF_BACKGROUND  0x0e
#define SPRITE_ROWS  15

#define ALL(colour)  ((colour) * 0x11111111u)
#define CLEAR        ALL(1)             /* colour 1 is transparent in a graphic */

typedef struct {
    const uint32_t *from;
    int             words, rows, x, y;
} graphic;

static graphic  graphics[GRAPHICS];
static uint32_t sheet[PICTURE_HEIGHT * ROW_WORDS];
static uint32_t background[PICTURE_HEIGHT * ROW_WORDS];
static uint32_t spread[256];            /* a bit for each pixel, to 0 or 1 in each */
static uint8_t  font[CHARACTERS][8];

static void make_spread(void)
{
    int i, k;

    for (i = 0; i < 256; i++)
        for (k = 0; k < 8; k++) if (i & 0x80 >> k) spread[i] |= 1u << k * 4;
}

/* decompressRLEImage: each row has 40 bytes for each plane, packed on their own. */
void unpack_image(const uint8_t *data, uint32_t *picture)
{
    int y, plane, x, count, step;

    for (y = 0; y < PICTURE_HEIGHT; y++, picture += ROW_WORDS) {
        for (x = 0; x < ROW_WORDS; x++) picture[x] = 0;
        for (plane = 0; plane < 4; plane++) {
            for (x = 0; x < ROW_WORDS; ) {
                count = *data++;
                if (count == 0x80) continue;
                step = count < 0x80;    /* or the same byte again */
                if (!step) count = 0x100 - count;
                for (; count >= 0; count--, data += step)
                    if (x < ROW_WORDS) picture[x++] |= spread[*data] << plane;
                if (!step) data++;
            }
        }
    }
}

static int word_of(const uint8_t *p)
{
    return p[0] << 8 | p[1];
}

/* The original also changes three characters when it starts. */
static void load_font(void)
{
    static const uint8_t dot[8] = { 0, 0, 0, 0, 0, 0, 0x10, 0 };
    int i;

    for (i = 0; i < CHARACTERS * 8; i++) font[i / 8][i % 8] = game_data[FONT + i];
    for (i = 0; i < 8; i++) {
        font['.' - ' '][i] = dot[i];
        font['_' - ' '][i] = i == 6 ? 0x7e : 0;
    }
    font['-' - ' '][3] = 0x7e;
}

void load_graphics(void)
{
    const uint8_t *p;
    graphic       *it;
    int            i, plane;

    if (!spread[1]) make_spread();
    p = game_data + SHEET_IMAGE;
    for (i = 0; i < PICTURE_HEIGHT * ROW_WORDS; i += 2) {
        sheet[i] = sheet[i + 1] = 0;
        for (plane = 0; plane < 4; plane++, p += 2) {
            sheet[i] |= spread[p[0]] << plane;
            sheet[i + 1] |= spread[p[1]] << plane;
        }
    }
    unpack_image(game_data + BACKGROUND_IMAGE, background);
    load_font();
    p = game_data + PARAMETERS;
    for (i = 0; i < GRAPHICS; i++, p += 16) {
        it = &graphics[i];
        it->from = i >= FIRST_OF_BACKGROUND && i <= LAST_OF_BACKGROUND ? background : sheet;
        it->from += word_of(p + 2) * ROW_WORDS + word_of(p) * 2;
        it->words = (word_of(p + 4) + 1) * 2;
        it->rows = word_of(p + 6) + 1;
        it->x = word_of(p + 8) * 16;
        it->y = word_of(p + 10);
    }
}

int graphic_rows(int number)
{
    return graphics[number].rows;
}

/* Draw pixels, given exclusive-or CLEAR, so that none is 0. */
static inline void overlay(uint32_t *to, uint32_t pixels)
{
    uint32_t mask;

    if (pixels == 0) return;
    mask = pixels | pixels >> 2;
    mask = (mask | mask >> 1) & ALL(1);
    mask = (mask << 4) - mask;
    *to ^= (*to ^ pixels ^ CLEAR) & mask;
}

/* ponytail: one loop for any x; split off the aligned graphics if it is slow. */
void draw_graphic(uint32_t *screen, int number, int x, int y, int rows)
{
    const uint32_t *from;
    const graphic  *it;
    uint32_t       *to, carry, pixels;
    int             shift, column, i, words;

    it = &graphics[number];
    from = it->from;
    words = it->words;
    shift = (x & 7) * 4;
    to = screen + y * ROW_WORDS + (x >> 3);
    for (; rows > 0; rows--, y++, from += ROW_WORDS, to += ROW_WORDS) {
        carry = 0;
        column = (x >> 3) - VIEW_X / 8;
        for (i = 0; i <= words; i++, column++) {
            pixels = i < words ? from[i] ^ CLEAR : 0;
            if ((unsigned) column < VIEW_WIDTH / 8
                && (y < VIEW_Y + VIEW_HEIGHT || (unsigned) (column - WHEEL_WIDTH / 8) >= (VIEW_WIDTH - 2 * WHEEL_WIDTH) / 8))
                overlay(to + i, pixels << shift | carry);
            carry = pixels >> 1 >> (31 - shift);
        }
    }
}

void draw_placed(uint32_t *screen, int number)
{
    draw_graphic(screen, number, graphics[number].x, graphics[number].y, graphics[number].rows);
}

void draw_fixed(uint32_t *screen, int number, int x, int y)
{
    const uint32_t *from;
    uint32_t       *to;
    int             row, i;

    from = graphics[number].from;
    to = screen + y * ROW_WORDS + (x >> 3);
    for (row = 0; row < graphics[number].rows; row++, from += ROW_WORDS, to += ROW_WORDS)
        for (i = 0; i < graphics[number].words; i++) overlay(to + i, from[i] ^ CLEAR);
}

void draw_background(uint32_t *screen)
{
    int i;

    for (i = 0; i < PICTURE_HEIGHT * ROW_WORDS; i++) screen[i] = background[i];
}

void fill_box(uint32_t *screen, int x, int y, int width, int height, int colour)
{
    uint32_t *to, mask;
    int       row, end, i;

    end = x + width;
    for (; x < end; x = (x | 7) + 1) {
        mask = ~0u << (x & 7) * 4;
        i = (x | 7) + 1 - end;
        if (i > 0) mask &= ~0u >> i * 4;
        to = screen + y * ROW_WORDS + (x >> 3);
        for (row = 0; row < height; row++, to += ROW_WORDS) *to ^= (*to ^ ALL(colour)) & mask;
    }
}

/*
 * A sprite has two bits for each pixel: plane 0 inverted, then plane 2. Its
 * colours 1 to 3 are the same as three of the race's colours.
 */
void draw_sprite(uint32_t *screen, int number, int y)
{
    static const uint8_t colours[] = { 1, 0, 15, 12 };
    const uint32_t *from;
    uint32_t       *to, pixels, out;
    int             row, i, k;

    from = graphics[number].from;
    to = screen + y * ROW_WORDS + (graphics[number].x >> 3);
    for (row = 0; row < SPRITE_ROWS; row++, from += ROW_WORDS, to += ROW_WORDS)
        for (i = 0; i < 2; i++) {
            pixels = from[i];
            out = 0;
            for (k = 0; k < 32; k += 4)
                out |= (uint32_t) colours[(~pixels >> k & 1) | (pixels >> k & 4) >> 1] << k;
            overlay(to + i, out ^ CLEAR);
        }
}

void draw_character(uint32_t *screen, int x, int y, int c, int colour)
{
    const uint8_t *from;
    uint32_t      *to, bits, mask;
    int            row, shift;

    from = font[c - ' '];
    to = screen + y * ROW_WORDS + (x >> 3);
    shift = (x & 7) * 4;
    for (row = 0; row < 8; row++, to += ROW_WORDS) {
        bits = spread[*from++];
        mask = (bits << 4) - bits;
        to[0] ^= (to[0] ^ ALL(colour)) & mask << shift;
        mask = mask >> 1 >> (31 - shift);
        if (mask) to[1] ^= (to[1] ^ ALL(colour)) & mask;
    }
}
