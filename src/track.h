#ifndef TRACK_H
#define TRACK_H

void load_track(void);
void load_segment_configuration(int segment);
void advance_segment(void);
void retreat_segment(void);
int  track_point(int index);

#endif
