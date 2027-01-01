/**
 * Picture.c
 *
 * This file is part of "Stunt Car Racer in C".
 *
 * This project recreates the Commodore Amiga version of the racing game
 * "Stunt Car Racer" in portable C code. It is free software provided without
 * warranty in the interests of education and software preservation.
 *
 * The original game and design is copyright (c) 1989 Geoff Crammond.
 * The recreated version is copyright (c) 2026-2027 David Thomas.
 */

/* Notes
 *
 * Pictures of 320 x 200 pixels, the graphics cut from them and text.
 *
 * The images and the graphics are unpacked once, from the Amiga's bit planes
 * to packed pixels, and every game shares them. Colour 1 is transparent in a
 * graphic. Pixels are exclusive-ored with CLEAR on the way to the screen, so
 * that 0 stands for a transparent pixel.
 */

#include "StuntCarRacer/Engine/Fast.h"
#include "StuntCarRacer/Engine/Picture.h"
#include "StuntCarRacer/Engine/Scene.h"
#include "StuntCarRacer/Engine/State.h"

/* ----------------------------------------------------------------------- */

#define SHEET_IMAGE 0x5beb6 /* 16 pixels at a time, a word from each plane */
#define PARAMETERS  0x5ba6c /* graphicsRenderingParameters */
#define FONT        0x11782 /* primaryFontBitmapData, from the space */

#define SMALL_FONT 0x18bc2

#define CHARACTERS  96
#define IMAGE_ROW   160   /* bytes, when not packed */
#define SMALL_WIDTH 6     /* of a small character */
#define SMALL_ROW   0xf00 /* from 32 small characters to the next 32 */

#define GRAPHICS            0x34
#define FIRST_OF_BACKGROUND 0x0a /* these five come from the background */
#define LAST_OF_BACKGROUND  0x0e
#define FIRST_OF_DUST       0x1d /* these eight are drawn at any pixel */
#define LAST_OF_DUST        0x24
#define SPRITES             12
#define SPRITE_ROWS         15
#define SPRITE_WORDS        2
#define RUNS 6100 /* words for the lists of runs, which take 6093 */

/**
 * A graphic, cut from a picture.
 */
typedef struct graphic
{
  const u32 *from;  /* top left, in the picture */
  int        words; /* width */
  int        rows;  /* height */
  int        x;     /* its own place on the screen */
  int        y;
  const u32 *runs; /* for overlay_runs(), or NULL */
} graphic_t;

static graphic_t graphics[GRAPHICS];
static u32       sheet[PICTURE_HEIGHT * ROW_WORDS];
static u32       background[PICTURE_HEIGHT * ROW_WORDS];
static u32       runs[RUNS];
static u32       spread[256]; /* a bit for each pixel, to 0 or 1 in each */
static u8        font[CHARACTERS][8];

/**
 * Make the table which spreads bits into pixels
 *
 * Each entry has the eight bits of its index as the lowest bits of eight
 * pixels, the highest bit leftmost.
 */
static void make_spread(void)
{
  int i; /* byte to spread */
  int k; /* bit, from the left */

  for (i = 0; i < 256; i++)
    for (k = 0; k < 8; k++)
      if (i & 0x80 >> k)
        spread[i] |= 1u << k * 4;
}

/**
 * decompressRLEImage: Unpack an image
 *
 * Each row has 40 bytes for each of the four planes, packed on their own. A
 * count below $80 comes before that many bytes and one more. A count above $80
 * comes before a byte to repeat.
 *
 * \param[in]  data    Packed image.
 * \param[out] picture Picture to fill.
 */
void unpack_image(const u8 *data, u32 *picture)
{
  int y;     /* row */
  int x;     /* word in the row */
  int plane; /* bit plane */
  int count; /* bytes to write, less one */
  int step;  /* 1 for a run of bytes, or 0 to repeat one */

  for (y = 0; y < PICTURE_HEIGHT; y++, picture += ROW_WORDS)
  {
    for (x = 0; x < ROW_WORDS; x++)
      picture[x] = 0;
    for (plane = 0; plane < 4; plane++)
    {
      for (x = 0; x < ROW_WORDS;)
      {
        count = *data++;
        if (count == 0x80)
          continue;
        step = count < 0x80; /* or the same byte again */
        if (!step)
          count = 0x100 - count;
        for (; count >= 0; count--, data += step)
          if (x < ROW_WORDS)
            picture[x++] |= spread[*data] << plane;
        if (!step)
          data++;
      }
    }
  }
}

/**
 * Read a big-endian word
 *
 * The original data has the byte order of the 68000.
 *
 * \param[in] p Word to read.
 *
 * \return      Word, 0 to $FFFF.
 */
static int word_of(const u8 *p)
{
  return p[0] << 8 | p[1];
}

/**
 * Draw part of an image that is not packed
 *
 * Each row of such an image has a word for each of the four planes in turn,
 * then the same for the next 16 pixels.
 *
 * \param[in,out] screen Screen to draw in.
 * \param[in]     x      Left of the part on the screen, a multiple of 8.
 * \param[in]     y      Top of the part on the screen.
 * \param[in]     data   First word of the part in the image.
 * \param[in]     groups Width in groups of 16 pixels.
 * \param[in]     rows   Height in rows.
 */
void draw_image(u32 *screen, int x, int y, const u8 *data, int groups, int rows)
{
  u32 *to;     /* next word of the screen */
  int  i;      /* group of pixels */
  int  plane;  /* bit plane */
  u32  pixels; /* first eight pixels of the group */
  u32  rest;   /* other eight */

  to = screen + y * ROW_WORDS + (x >> 3);
  for (; rows > 0; rows--)
  {
    for (i = 0; i < groups; i++)
    {
      pixels = rest = 0;
      for (plane = 0; plane < 4; plane++, data += 2)
      {
        pixels |= spread[data[0]] << plane;
        rest   |= spread[data[1]] << plane;
      }
      *to++ = pixels;
      *to++ = rest;
    }
    data += IMAGE_ROW - groups * 8;
    to   += ROW_WORDS - groups * 2;
  }
}

/**
 * Draw the title
 *
 * The original's loader shows this picture while it loads the game.
 *
 * \param[out] screen Screen to fill.
 */
void scr_draw_title(u32 *screen)
{
  draw_image(
      screen, 0, 0, game_data + SCR_TITLE_PALETTE + 32, 20, PICTURE_HEIGHT);
}

/**
 * Colour what is round a shape
 *
 * The pixels inside the shape stay as they are.
 *
 * \param[in,out] screen Screen to draw in.
 * \param[in]     x      Left of the part on the screen, a multiple of 8.
 * \param[in]     y      Top of the part on the screen.
 * \param[in]     shape  Bits, which are 1 inside the shape.
 * \param[in]     bytes  Width in groups of 8 pixels.
 * \param[in]     rows   Height in rows.
 * \param[in]     colour Colour, 0 to 15.
 */
void colour_round(
    u32 *screen, int x, int y, const u8 *shape, int bytes, int rows, int colour)
{
  u32 *to;   /* row of the screen */
  int  i;    /* byte of the shape */
  u32  mask; /* pixels to keep */

  to = screen + y * ROW_WORDS + (x >> 3);
  for (; rows > 0; rows--, to += ROW_WORDS)
    for (i = 0; i < bytes; i++)
    {
      mask  = spread[*shape++] * 15;
      to[i] = (to[i] & mask) | (ALL(colour) & ~mask);
    }
}

/**
 * Load the font
 *
 * Copies the characters, with the three that the original also changes when it
 * starts.
 */
static void load_font(void)
{
  static const u8 dot[8] = {0, 0, 0, 0, 0, 0, 0x10, 0};
  int             i; /* byte of the font */

  for (i = 0; i < CHARACTERS * 8; i++)
    font[i / 8][i % 8] = game_data[FONT + i];
  for (i = 0; i < 8; i++)
  {
    font['.' - ' '][i] = dot[i];
    font['_' - ' '][i] = i == 6 ? 0x7e : 0;
  }
  font['-' - ' '][3] = 0x7e;
}

/**
 * Change the wheels' sprites to the colours of a race
 *
 * The Amiga shows them in colours of their own.
 */
static void recolour_sprites(void)
{
  static const u8 colours[] = {1, 0, 15, 12};

  int  i;      /* sprite */
  u32 *p;      /* word of the sheet */
  int  row;    /* row of the sprite */
  int  column; /* word in the row */
  u32  out;    /* pixels in the new colours */
  int  k;      /* bits to the pixel */

  for (i = WHEEL_SPRITES; i < WHEEL_SPRITES + SPRITES; i++)
    for (row = 0; row < SPRITE_ROWS; row++)
      for (column = 0; column < SPRITE_WORDS; column++)
      {
        p   = sheet + (graphics[i].from - sheet) + row * ROW_WORDS + column;
        out = 0;
        for (k = 0; k < 32; k += 4)
          out |= (u32)colours[(~*p >> k & 1) | (*p >> k & 4) >> 1] << k;
        *p = out;
      }
}

/**
 * Skip to the start of a run
 *
 * Adds runs that change nothing where one skip is not enough.
 *
 * \param[out] out  Place for the run.
 * \param[in]  skip Words from the start of the last run.
 * \param[in]  n    Solid words in the run, or 0.
 *
 * \return          Place after the first word of the run.
 */
static u32 *start_run(u32 *out, int skip, int n)
{
  for (; skip > ROW_WORDS; skip -= ROW_WORDS)
  {
    *out++ = RUN(0, ROW_WORDS * 4);
    *out++ = 0;
    *out++ = ~0u;
  }
  *out++ = RUN(n, skip * 4);
  return out;
}

/**
 * List the runs of a graphic
 *
 * Fast.h describes the list.
 *
 * \param[in]  it  Graphic.
 * \param[out] out Place for the list.
 *
 * \return         Place after the list.
 */
static u32 *list_runs(const graphic_t *it, u32 *out)
{
  int        row;  /* row */
  const u32 *from; /* row of the graphic */
  int        i;    /* word in the row */
  int        last; /* place of the last run, in words from the first */
  u32        mask; /* solid pixels of a word */
  int        n;    /* solid words in the run */

  last = 0;
  for (row = 0; row < it->rows; row++)
  {
    from = it->from + row * ROW_WORDS;
    for (i = 0; i < it->words;)
    {
      mask = solid(from[i] ^ CLEAR);
      for (n = 0; n < LONGEST_RUN && i + n < it->words; n++)
        if (solid(from[i + n] ^ CLEAR) != ~0u)
          break;
      if (mask)
      {
        out  = start_run(out, row * ROW_WORDS + i - last, n);
        last = row * ROW_WORDS + i;
      }
      if (n)
      {
        for (; n > 0; n--)
          *out++ = from[i++];
        continue;
      }
      if (mask)
      {
        *out++ = from[i] & mask;
        *out++ = ~mask;
      }
      i++;
    }
  }
  return start_run(out, it->rows * ROW_WORDS - last, 0);
}

/**
 * Load the graphics
 *
 * Unpacks the sheet of graphics and the race's background, then finds each
 * graphic in them. Call this once, before the rest.
 */
void load_graphics(void)
{
  const u8  *p;   /* parameters */
  int        i;   /* graphic */
  graphic_t *it;  /* graphic to set up */
  u32       *out; /* place for the next list of runs */

  if (!spread[1])
    make_spread();
  draw_image(sheet, 0, 0, game_data + SHEET_IMAGE, 20, PICTURE_HEIGHT);
  unpack_image(game_data + BACKGROUND_IMAGE, background);
  load_font();
  p = game_data + PARAMETERS;
  for (i = 0; i < GRAPHICS; i++, p += 16)
  {
    it        = &graphics[i];
    it->from  = i >= FIRST_OF_BACKGROUND && i <= LAST_OF_BACKGROUND ? background
                                                                    : sheet;
    it->from += word_of(p + 2) * ROW_WORDS + word_of(p) * 2;
    it->words = (word_of(p + 4) + 1) * 2;
    it->rows  = word_of(p + 6) + 1;
    it->x     = word_of(p + 8) * 16;
    it->y     = word_of(p + 10);
  }
  recolour_sprites();
  out = runs;
  for (i = 0; i < GRAPHICS; i++)
  {
    if (i >= FIRST_OF_DUST && i <= LAST_OF_DUST)
      continue;
    graphics[i].runs = out;
    out              = list_runs(&graphics[i], out);
  }
}

/**
 * Find the height of a graphic
 *
 * The height is that in the original's parameters.
 *
 * \param[in] number Graphic.
 *
 * \return           Height in rows.
 */
int graphic_rows(int number)
{
  return graphics[number].rows;
}

/**
 * Draw some columns of a graphic
 *
 * Leaves out the columns that the graphic does not have.
 *
 * \param[in,out] to    Place in the screen.
 * \param[in]     from  Place in the graphic.
 * \param[in]     first First word of each row that may show.
 * \param[in]     last  Word after the last that may show.
 * \param[in]     words Words in a row of the graphic.
 * \param[in]     rows  Rows.
 */
static void overlay_part(
    u32 *to, const u32 *from, int first, int last, int words, int rows)
{
  if (first < 0)
    first = 0;
  if (last > words)
    last = words;
  if (first < last)
    overlay_block(to + first, from + first, last - first, rows);
}

/**
 * Draw a graphic in the changing part of the screen
 *
 * Draws the top rows of a graphic at any place, but only inside the view and
 * the two pieces below its ends where the wheels are.
 *
 * \param[in,out] screen Screen to draw in.
 * \param[in]     number Graphic.
 * \param[in]     x      Horizontal place on the screen.
 * \param[in]     y      Vertical place on the screen.
 * \param[in]     rows   Rows to draw.
 */
void draw_graphic(u32 *screen, int number, int x, int y, int rows)
{
  const graphic_t *it;     /* graphic */
  const u32       *from;   /* row of the graphic */
  int              words;  /* words in a row of the graphic */
  int              shift;  /* bits to shift the pixels to the right */
  u32             *to;     /* row of the screen */
  int              left;   /* first word in the view */
  int              right;  /* word after the last in the view */
  int              above;  /* rows above the bottom of the view */
  u32              carry;  /* pixels shifted out of the last word */
  int              column; /* word across the view */
  int              i;      /* word in the row */
  u32              pixels; /* next eight pixels */

  it    = &graphics[number];
  from  = it->from;
  words = it->words;
  shift = (x & 7) * 4;
  to    = screen + y * ROW_WORDS + (x >> 3);
  if (shift == 0)
  {
    left  = VIEW_X / 8 - (x >> 3);
    right = left + VIEW_WIDTH / 8;
    above = VIEW_Y + VIEW_HEIGHT - y;
    above = above < 0 ? 0 : above > rows ? rows : above;
    if (words <= WHEEL_WIDTH / 8 && (left == 0 || right == words))
      above = rows; /* the rows below the view show too */
    if (it->runs && left <= 0 && right >= words)
      overlay_runs(to, it->runs, above);
    else
      overlay_part(to, from, left, right, words, above);
    if (above == rows)
      return;
    to   += above * ROW_WORDS;
    from += above * ROW_WORDS;
    rows -= above;
    overlay_part(to, from, left, left + WHEEL_WIDTH / 8, words, rows);
    overlay_part(to, from, right - WHEEL_WIDTH / 8, right, words, rows);
    return;
  }
  for (; rows > 0; rows--, y++, from += ROW_WORDS, to += ROW_WORDS)
  {
    carry  = 0;
    column = (x >> 3) - VIEW_X / 8;
    for (i = 0; i <= words; i++, column++)
    {
      pixels = i < words ? from[i] ^ CLEAR : 0;
      if ((unsigned)column < VIEW_WIDTH / 8 &&
          (y < VIEW_Y + VIEW_HEIGHT || (unsigned)(column - WHEEL_WIDTH / 8) >=
                                           (VIEW_WIDTH - 2 * WHEEL_WIDTH) / 8))
        overlay(to + i, pixels << shift | carry);
      carry = pixels >> 1 >> (31 - shift);
    }
  }
}

/**
 * Draw a graphic at its own place
 *
 * The place comes from the original's parameters. Draws only in the changing
 * part of the screen.
 *
 * \param[in,out] screen Screen to draw in.
 * \param[in]     number Graphic.
 */
void draw_placed(u32 *screen, int number)
{
  draw_graphic(screen,
               number,
               graphics[number].x,
               graphics[number].y,
               graphics[number].rows);
}

/**
 * Draw a graphic anywhere on the screen
 *
 * Draws all of a graphic, without limits, at a place which is a multiple of
 * eight pixels across.
 *
 * \param[in,out] screen Screen to draw in.
 * \param[in]     number Graphic.
 * \param[in]     x      Horizontal place, a multiple of 8.
 * \param[in]     y      Vertical place on the screen.
 */
void draw_fixed(u32 *screen, int number, int x, int y)
{
  const u32 *from; /* row of the graphic */
  u32       *to;   /* row of the screen */
  int        row;  /* row */
  int        i;    /* word in the row */

  from = graphics[number].from;
  to   = screen + y * ROW_WORDS + (x >> 3);
  for (row = 0; row < graphics[number].rows;
       row++, from += ROW_WORDS, to += ROW_WORDS)
    for (i = 0; i < graphics[number].words; i++)
      overlay(to + i, from[i] ^ CLEAR);
}

/**
 * Draw the background of the race
 *
 * Replaces the whole of the screen.
 *
 * \param[out] screen Screen to fill.
 */
void draw_background(u32 *screen)
{
  int i; /* word of the screen */

  for (i = 0; i < PICTURE_HEIGHT * ROW_WORDS; i++)
    screen[i] = background[i];
}

/**
 * Fill a box
 *
 * Works down one column of words at a time, with a mask for the ends.
 *
 * \param[in,out] screen Screen to draw in.
 * \param[in]     x      Left of the box.
 * \param[in]     y      Top of the box.
 * \param[in]     width  Width in pixels.
 * \param[in]     height Height in pixels.
 * \param[in]     colour Colour, 0 to 15.
 */
void fill_box(u32 *screen, int x, int y, int width, int height, int colour)
{
  int  end;  /* right of the box */
  u32  mask; /* pixels to change in this column */
  int  i;    /* pixels past the right of the box */
  u32 *to;   /* word of the screen */
  int  row;  /* row of the box */

  end = x + width;
  for (; x < end; x = (x | 7) + 1)
  {
    mask = ~0u << (x & 7) * 4;
    i    = (x | 7) + 1 - end;
    if (i > 0)
      mask &= ~0u >> i * 4;
    to = screen + y * ROW_WORDS + (x >> 3);
    for (row = 0; row < height; row++, to += ROW_WORDS)
      *to ^= (*to ^ ALL(colour)) & mask;
  }
}

/**
 * Draw a sprite of a wheel
 *
 * A sprite has two bits for each pixel: plane 0 inverted, then plane 2. Draws
 * it in the nearest of the race's colours. Its colours 1 to 3 are the same as
 * three of those.
 *
 * \param[in,out] screen Screen to draw in.
 * \param[in]     number Graphic.
 * \param[in]     y      Vertical place on the screen.
 */
void draw_sprite(u32 *screen, int number, int y)
{
  const graphic_t *it; /* graphic */

  it = &graphics[number];
  overlay_runs(screen + y * ROW_WORDS + (it->x >> 3), it->runs, SPRITE_ROWS);
}

/**
 * Draw a row of a character
 *
 * Leaves what is behind the character.
 *
 * \param[in,out] to     Word of the screen with the leftmost pixel.
 * \param[in]     shift  Bits to shift the pixels to the right.
 * \param[in]     row    The row, as eight bits.
 * \param[in]     colour Colour, 0 to 15.
 */
static inline void draw_bits(u32 *to, int shift, int row, int colour)
{
  u32 mask; /* all the bits of the pixels to change */

  mask   = spread[row] * 15;
  to[0] ^= (to[0] ^ ALL(colour)) & mask << shift;
  mask   = mask >> 1 >> (31 - shift);
  if (mask)
    to[1] ^= (to[1] ^ ALL(colour)) & mask;
}

/**
 * Draw a character
 *
 * The pixels round it stay as they are.
 *
 * \param[in,out] screen Screen to draw in.
 * \param[in]     x      Horizontal place on the screen.
 * \param[in]     y      Vertical place on the screen.
 * \param[in]     c      Character.
 * \param[in]     colour Colour, 0 to 15.
 */
void draw_character(u32 *screen, int x, int y, int c, int colour)
{
  const u8 *from; /* row of the character */
  u32      *to;   /* row of the screen */
  int       row;  /* row */

  from = font[c - ' '];
  to   = screen + y * ROW_WORDS + (x >> 3);
  for (row = 0; row < 8; row++, to += ROW_WORDS)
    draw_bits(to, (x & 7) * 4, *from++, colour);
}

/**
 * Draw a small character
 *
 * This has the font for the names under the portraits. It has 32 characters to
 * a row, each six pixels wide, in an image of which only plane 0 matters.
 *
 * \param[in,out] screen Screen to draw in.
 * \param[in]     x      Horizontal place on the screen.
 * \param[in]     y      Vertical place on the screen.
 * \param[in]     c      Character.
 * \param[in]     colour Colour, 0 to 15.
 */
void draw_small_character(u32 *screen, int x, int y, int c, int colour)
{
  const u8 *from;  /* row of the character */
  u32      *to;    /* row of the screen */
  int       place; /* of the character, in pixels from the left */
  int       row;   /* row */
  u32       bits;  /* 32 pixels of the font */

  c     = (c - ' ') & 0x7f;
  place = (c & 31) * SMALL_WIDTH;
  from  = game_data + SMALL_FONT + (c >> 5) * SMALL_ROW + (place >> 4) * 8;
  to    = screen + y * ROW_WORDS + (x >> 3);
  for (row = 0; row < 8; row++, from += IMAGE_ROW, to += ROW_WORDS)
  {
    bits = (u32)word_of(from) << 16 | word_of(from + 8);
    draw_bits(to, (x & 7) * 4, bits << (place & 15) >> 24 & 0xfc, colour);
  }
}

/**
 * Draw some text
 *
 * Draws until the end of the text or the given length.
 *
 * \param[in,out] screen Screen to draw in.
 * \param[in]     x      Horizontal place on the screen.
 * \param[in]     y      Vertical place on the screen.
 * \param[in]     text   Text, which $FF can end.
 * \param[in]     length Most characters to draw.
 * \param[in]     colour Colour, 0 to 15.
 *
 * \return               Horizontal place after the text.
 */
int draw_text(u32 *screen, int x, int y, const u8 *text, int length, int colour)
{
  for (; length > 0 && *text != TEXT_END; length--, x += CHARACTER_WIDTH)
    draw_character(screen, x, y, *text++, colour);
  return x;
}
