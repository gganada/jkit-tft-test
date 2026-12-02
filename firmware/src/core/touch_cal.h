/*
 * touch_cal.h - three-point affine touch calibration
 *
 *   x = (A*ra + B*rb + C) / D,   y = (E*ra + F*rb + G) / D
 *
 * ra, rb are the raw ADC positions along the two plates. An affine map covers
 * any rotation, mirroring, axis swap, scale and offset between panel and LCD,
 * so the calibration does not depend on how the shield is oriented.
 * (Integer form of the method in TI application report SLYT277.)
 */
#ifndef TOUCH_CAL_H
#define TOUCH_CAL_H

#include <stdint.h>

typedef struct {
    int32_t a, b, c, e, f, g, d;
} touch_cal_t;

typedef struct { int16_t x, y; } point_t;

/* Solves the map from three raw/screen point pairs. Returns 0 if the raw
 * points are (nearly) collinear, i.e. the press positions were not usable. */
uint8_t touch_cal_solve(touch_cal_t *cal, const point_t raw[3], const point_t screen[3]);

/* Maps a raw sample to screen coordinates (not clipped). */
point_t touch_cal_map(const touch_cal_t *cal, int16_t ra, int16_t rb);

/* Plausibility of a loaded/solved map (non-zero divider). */
uint8_t touch_cal_valid(const touch_cal_t *cal);

#endif
