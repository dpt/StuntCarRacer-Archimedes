#ifndef MATHS_H
#define MATHS_H

#include <stdint.h>

/* The game's random state: five bytes, saved and restored for replays. */
typedef struct {
    uint32_t high;      /* randomSeed1 and randomSeed2 */
    uint8_t  low;       /* randomSeed3 */
} random_state;

typedef struct {
    int      angle;     /* 16-bit angle, sign-extended; $4000 is a quarter turn */
    unsigned ratio;     /* smaller / larger side, 0.16 fixed point */
} polar;

/* Widen the tables from the original data. Call this first. */
void maths_init(const uint8_t *game_data);

int   sine(int angle);
int   cosine(int angle);
polar angle_of(int x, int y);                      /* calculateDivision */
int   magnitude(int x, int y, unsigned ratio);     /* calculateVectorMagnitude */
int   next_random(random_state *state);

#endif
