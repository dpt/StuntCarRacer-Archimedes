#ifndef INPUT_H
#define INPUT_H

#include "state.h"

/* inputStateFlags */
#define INPUT_ACCELERATE 0x01
#define INPUT_BRAKE      0x02
#define INPUT_LEFT       0x04
#define INPUT_RIGHT      0x08
#define INPUT_BOOST      0x10

void process_player_input(game_state *g);
void update_engine_pitch(game_state *g);

#endif
