#ifndef OPPONENT_H
#define OPPONENT_H

/* One step, after locate_player(); on_map is what that returned. */
void update_opponent(int on_map);

/* Put the opponent's car above the road at its segment and lateral position. */
void place_opponent(void);

#endif
