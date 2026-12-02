/*
 * touch_track.h - turns periodic touch samples into pen events
 *
 * Pen down needs TT_DOWN_SAMPLES pressed samples in a row and pen up needs
 * TT_UP_SAMPLES released samples, so contact bounce does not split a stroke.
 * A single sample that jumps further than TT_JUMP_PX from the pen position is
 * treated as noise; a second one in the same direction is accepted.
 */
#ifndef TOUCH_TRACK_H
#define TOUCH_TRACK_H

#include <stdint.h>

#define TT_DOWN_SAMPLES 2
#define TT_UP_SAMPLES   3
#define TT_JUMP_PX      40

typedef enum { TOUCH_NONE = 0, TOUCH_DOWN, TOUCH_MOVE, TOUCH_UP } touch_evt_type_t;

typedef struct {
    touch_evt_type_t type;
    int16_t x, y;
} touch_evt_t;

typedef struct {
    uint8_t down;
    uint8_t pressed_run, released_run, jump_run;
    int16_t x, y;
} touch_track_t;

void touch_track_init(touch_track_t *t);

/* Feeds one sample (x, y are ignored when not pressed). Returns 1 and fills
 * *e when an event results. */
uint8_t touch_track_update(touch_track_t *t, uint8_t pressed, int16_t x, int16_t y, touch_evt_t *e);

#endif
