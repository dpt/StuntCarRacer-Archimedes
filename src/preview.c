/*
 * The track preview. Comments name the original routines.
 */
#include "preview.h"
#include "paint.h"
#include "picture.h"
#include "position.h"
#include "scene.h"
#include "state.h"

#define PREVIEW_IMAGE 0x1d294
#define TRACK_NAMES   0x106aa
#define NAME_LENGTH   15
#define NAME_COLUMNS  0x52b9a           /* trackDisplayYOffsets */
#define TEXT          0x55c54           /* leagueTextTable */
#define THE           0x5b
#define INSTRUCTIONS  0x2f
#define TEXT_END      0xff
#define CHARACTER     7

/* Returns the x after it. */
static int draw_text(uint32_t *screen, int x, int y, const uint8_t *text, int length, int colour)
{
    for (; length > 0 && *text != TEXT_END; length--, x += CHARACTER) draw_character(screen, x, y, *text++, colour);
    return x;
}

/* renderTrackPreviewSegment: the segment x across and z away, if there is one. */
static void draw_square(game_state *g, uint32_t *view, int x, int z)
{
    int swap, segment;

    if (g->cameraRotationFlags & 0x40) {
        swap = x;
        x = z;
        z = -swap;
    }
    if (g->cameraRotationFlags & 0x80) {
        x = -x;
        z = -z;
    }
    x += g->trackViewOffsetX;
    z += g->trackViewOffsetY;
    if ((unsigned) x >= 16 || (unsigned) z >= 16) return;
    segment = g->trackSegmentGrid[z << 4 | x];
    if (segment == 0xff) return;
    build_preview_segment(g, segment);
    paint_preview_segment(g, view);
}

/* runTrackPreviewScreen, renderTrackPreview and renderTrackPreviewGrid */
void draw_preview(game_state *g, uint32_t *screen, int side)
{
    static const uint8_t camera_x[4] = { 4, 0, 4, 8 }, camera_z[4] = { 0, 4, 8, 4 };
    uint32_t *view;
    int       x, z;

    unpack_image(game_data + PREVIEW_IMAGE, screen);
    x = game_data[NAME_COLUMNS + g->currentTrackID] * CHARACTER;
    x = draw_text(screen, x, 172, game_data + TEXT + THE, NAME_LENGTH, 15);
    draw_text(screen, x, 172, game_data + TRACK_NAMES + g->currentTrackID * 16, NAME_LENGTH, 15);
    draw_text(screen, 3 * CHARACTER, 192, game_data + TEXT + INSTRUCTIONS, 99, 3);

    side &= 3;
    g->cameraWorld[X] = camera_x[side] << 24;
    g->cameraWorld[Y] = 0x03f00000;
    g->cameraWorld[Z] = camera_z[side] << 24;
    g->cameraAngle[Y] = W(side << 14);
    g->viewportCenterY = 0x700;
    calculate_camera_transform(g);

    /* From far to near, and in each row from both ends to the middle. */
    view = screen + VIEW_Y * ROW_WORDS + VIEW_X / 8;
    for (z = 16; z >= 0; z--) {
        for (x = 8; x > 0; x--) draw_square(g, view, x, z);
        for (x = -8; x <= 0; x++) draw_square(g, view, x, z);
    }
}
