/*
 * canvas.h - one writing area: collects pen events into strokes and decides
 * when a character is finished (CANVAS_PAUSE_MS after the pen was lifted,
 * proposal: "펜을 떼고 1초가 지나면 그 글자를 인식").
 * Drawing is left to the caller: canvas_handle() returns the segment to draw.
 */
#ifndef CANVAS_H
#define CANVAS_H

#include <stdint.h>
#include "stroke.h"
#include "touch_track.h"

#define CANVAS_PAUSE_MS 1000
#define CANVAS_INSET    2       /* strokes are kept this far inside the border */

typedef struct { int16_t x0, y0, x1, y1; } seg_t;

typedef struct {
    int16_t x, y, w, h;         /* screen rectangle */
    stroke_buf_t strokes;       /* canvas-relative points */
    uint8_t  pen;               /* a stroke is in progress */
    uint8_t  armed;             /* something written, waiting for the pause */
    int16_t  lx, ly;            /* last screen point of the stroke */
    uint32_t up_at;
} canvas_t;

void    canvas_init(canvas_t *c, int16_t x, int16_t y, int16_t w, int16_t h);
void    canvas_clear(canvas_t *c);
uint8_t canvas_contains(const canvas_t *c, int16_t x, int16_t y);

/* Feeds a pen event. Returns 1 with *seg set when ink should be drawn. */
uint8_t canvas_handle(canvas_t *c, const touch_evt_t *e, uint32_t now, seg_t *seg);

/* Returns 1 once when the character is finished (pause after pen up). */
uint8_t canvas_due(canvas_t *c, uint32_t now);

uint8_t canvas_empty(const canvas_t *c);

#endif
