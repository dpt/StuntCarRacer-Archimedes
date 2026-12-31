/* What the player sees in front of the view: dust, the car, its wheels, chains and messages. */
#ifndef COCKPIT_H
#define COCKPIT_H

#include <stdint.h>
#include "state.h"

/* After paint_scene(). The host shows only the parts of the screen in picture.h. */
void draw_cockpit(game_state *g, uint32_t *screen);

/* After draw_cockpit(); the original's wheels have hardware sprites. */
void draw_wheel_sprites(game_state *g, uint32_t *screen);

void draw_message(game_state *g, uint32_t *screen);

void turn_wheels(game_state *g);        /* 50 times a second */
void clear_dust(game_state *g);         /* at the start of a race */
void update_suspension(game_state *g);  /* and draw_cockpit() does this */

#endif
