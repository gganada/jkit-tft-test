#include "stroke.h"

static uint16_t pack(int16_t x, int16_t y)
{
    if (x < 0) x = 0;
    if (x > STROKE_MAX_X) x = STROKE_MAX_X;
    if (y < 0) y = 0;
    if (y > STROKE_MAX_Y) y = STROKE_MAX_Y;
    return (uint16_t)(((uint16_t)x << 7) | (uint16_t)y);
}

void stroke_clear(stroke_buf_t *s)
{
    s->n = 0;
    s->compactions = 0;
}

/* drops every second interior point of every stroke (endpoints and pen-up marks stay) */
static void compact(stroke_buf_t *s)
{
    uint16_t w = 0, i = 0;
    while (i < s->n) {
        uint16_t start = i;
        while (i < s->n && !stroke_is_up(s->pts[i])) i++;      /* [start, i) is one stroke */
        for (uint16_t k = start; k < i; k++) {
            uint8_t endpoint = (k == start) || (k == i - 1);
            if (endpoint || ((k - start) & 1) == 0) s->pts[w++] = s->pts[k];
        }
        if (i < s->n) s->pts[w++] = s->pts[i++];               /* the pen-up mark */
    }
    s->n = w;
    s->compactions++;
}

static void append(stroke_buf_t *s, uint16_t p)
{
    if (s->n >= STROKE_MAX_POINTS) compact(s);
    if (s->n < STROKE_MAX_POINTS) s->pts[s->n++] = p;
}

void stroke_add(stroke_buf_t *s, int16_t x, int16_t y)
{
    uint16_t p = pack(x, y);
    if (s->n && !stroke_is_up(s->pts[s->n - 1])) {
        uint16_t q = s->pts[s->n - 1];
        int16_t dx = stroke_x(p) - stroke_x(q), dy = stroke_y(p) - stroke_y(q);
        if (dx < 0) dx = (int16_t)-dx;
        if (dy < 0) dy = (int16_t)-dy;
        if (dx < STROKE_MIN_STEP && dy < STROKE_MIN_STEP) return;
    }
    append(s, p);
}

void stroke_pen_up(stroke_buf_t *s)
{
    if (s->n && !stroke_is_up(s->pts[s->n - 1])) append(s, STROKE_PEN_UP);
}

uint16_t stroke_point_count(const stroke_buf_t *s)
{
    uint16_t c = 0;
    for (uint16_t i = 0; i < s->n; i++)
        if (!stroke_is_up(s->pts[i])) c++;
    return c;
}

uint8_t stroke_bbox(const stroke_buf_t *s, int16_t *x0, int16_t *y0, int16_t *x1, int16_t *y1)
{
    uint8_t any = 0;
    for (uint16_t i = 0; i < s->n; i++) {
        uint16_t p = s->pts[i];
        if (stroke_is_up(p)) continue;
        int16_t x = stroke_x(p), y = stroke_y(p);
        if (!any) { *x0 = *x1 = x; *y0 = *y1 = y; any = 1; continue; }
        if (x < *x0) *x0 = x;
        if (x > *x1) *x1 = x;
        if (y < *y0) *y0 = y;
        if (y > *y1) *y1 = y;
    }
    return any;
}
