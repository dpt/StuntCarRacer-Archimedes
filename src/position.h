#ifndef POSITION_H
#define POSITION_H

void calculate_camera_transform(void);
int  locate_player(void);
void place_player(int segment);

/* Turn a point in the current segment's track data to the view's direction. */
void transform_segment(int segment);
extern int square_x, square_z;          /* the segment's square, relative to the car's */
void centre_transform(int a, int b, int *x, int *y);

#endif
