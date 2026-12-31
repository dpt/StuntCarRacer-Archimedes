/* What the player sees in front of the view: dust, the car, its wheels, chains and messages. */
#ifndef COCKPIT_H
#define COCKPIT_H

#include <stdint.h>

/* After paint_scene(). The host shows only the parts of the screen in picture.h. */
void draw_cockpit(uint32_t *screen);

/* After draw_cockpit(); the original's wheels have hardware sprites. */
void draw_wheel_sprites(uint32_t *screen);

void turn_wheels(void);         /* 50 times a second */
void clear_dust(void);          /* at the start of a race */
void update_suspension(void);   /* and draw_cockpit() does this */

#endif
