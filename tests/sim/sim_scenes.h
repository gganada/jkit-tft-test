/* sim_scenes.h - screens rendered by make sim (and checked by the app tests) */
#ifndef SIM_SCENES_H
#define SIM_SCENES_H

#include <stddef.h>

typedef struct { const char *name; void (*draw)(void); } sim_scene_t;

extern const sim_scene_t sim_scenes[];
extern const size_t sim_scene_count;

/* input helpers for scenes and tests */
void sim_tap(int x, int y);
void sim_write(const int *xy, int n);          /* one stroke on the screen */
void sim_wait(unsigned ms);                    /* advances time and runs ui_tick */
void sim_press(unsigned char switches);

#endif
