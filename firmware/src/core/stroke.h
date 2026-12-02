/*
 * stroke.h - handwriting as a list of points (no bitmap: SRAM is 4 KB)
 *
 * A point is packed into 16 bits relative to the canvas origin: x (9 bits,
 * 0..510) and y (7 bits, 0..127). STROKE_PEN_UP separates strokes.
 * When the buffer fills up, every stroke is thinned (every second interior
 * point dropped) so long, slow writing keeps its shape instead of being cut.
 */
#ifndef STROKE_H
#define STROKE_H

#include <stdint.h>

#define STROKE_MAX_POINTS 300
#define STROKE_PEN_UP     0xFFFFu
#define STROKE_MAX_X      510
#define STROKE_MAX_Y      127
#define STROKE_MIN_STEP   2         /* px: closer samples are not stored */

typedef struct {
    uint16_t pts[STROKE_MAX_POINTS];
    uint16_t n;
    uint8_t  compactions;           /* how often the buffer had to be thinned */
} stroke_buf_t;

void     stroke_clear(stroke_buf_t *s);
void     stroke_add(stroke_buf_t *s, int16_t x, int16_t y);  /* canvas coordinates, clamped */
void     stroke_pen_up(stroke_buf_t *s);
uint16_t stroke_point_count(const stroke_buf_t *s);         /* excluding pen-up marks */

static inline uint8_t  stroke_is_up(uint16_t p) { return p == STROKE_PEN_UP; }
static inline int16_t  stroke_x(uint16_t p) { return (int16_t)(p >> 7); }
static inline int16_t  stroke_y(uint16_t p) { return (int16_t)(p & 0x7F); }

/* bounding box of all points; returns 0 if there are none */
uint8_t stroke_bbox(const stroke_buf_t *s, int16_t *x0, int16_t *y0, int16_t *x1, int16_t *y1);

#endif
