/*
 * pen.h - touch input service: samples the panel every PEN_SAMPLE_MS, maps raw
 * values through the calibration and reports pen events in screen coordinates.
 */
#ifndef PEN_H
#define PEN_H

#include <stdint.h>
#include "touch_track.h"
#include "touch_cal.h"

#define PEN_SAMPLE_MS 5
#define PEN_EDGE_MARGIN 12          /* px outside the screen still taken as the pen */

void pen_init(void);
void pen_set_calibration(const touch_cal_t *cal);
uint8_t pen_poll(touch_evt_t *e);   /* 1 if an event was produced */
void pen_reset(void);               /* drop the current stroke state */
uint8_t pen_on_screen(point_t p);   /* 0 for contacts on the film border (see pen.c) */

#endif
