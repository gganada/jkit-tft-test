#include "canvas.h"

void canvas_init(canvas_t *c, int16_t x, int16_t y, int16_t w, int16_t h)
{
    if (w > STROKE_MAX_X + 1) w = STROKE_MAX_X + 1;
    if (h > STROKE_MAX_Y + 1) h = STROKE_MAX_Y + 1;
    c->x = x; c->y = y; c->w = w; c->h = h;
    canvas_clear(c);
}

void canvas_clear(canvas_t *c)
{
    stroke_clear(&c->strokes);
    c->pen = 0;
    c->armed = 0;
}

uint8_t canvas_contains(const canvas_t *c, int16_t x, int16_t y)
{
    return x >= c->x && x < c->x + c->w && y >= c->y && y < c->y + c->h;
}

uint8_t canvas_empty(const canvas_t *c) { return c->strokes.n == 0; }

static int16_t clampi(int16_t v, int16_t lo, int16_t hi) { return v < lo ? lo : (v > hi ? hi : v); }

uint8_t canvas_handle(canvas_t *c, const touch_evt_t *e, uint32_t now, seg_t *seg)
{
    int16_t x = clampi(e->x, (int16_t)(c->x + CANVAS_INSET), (int16_t)(c->x + c->w - 1 - CANVAS_INSET));
    int16_t y = clampi(e->y, (int16_t)(c->y + CANVAS_INSET), (int16_t)(c->y + c->h - 1 - CANVAS_INSET));

    switch (e->type) {
    case TOUCH_DOWN:
        if (!canvas_contains(c, e->x, e->y)) return 0;      /* strokes start inside only */
        c->pen = 1;
        c->armed = 0;
        stroke_add(&c->strokes, (int16_t)(x - c->x), (int16_t)(y - c->y));
        *seg = (seg_t){ x, y, x, y };
        c->lx = x; c->ly = y;
        return 1;
    case TOUCH_MOVE:
        if (!c->pen) return 0;
        stroke_add(&c->strokes, (int16_t)(x - c->x), (int16_t)(y - c->y));
        *seg = (seg_t){ c->lx, c->ly, x, y };
        c->lx = x; c->ly = y;
        return 1;
    case TOUCH_UP:
        if (!c->pen) return 0;
        stroke_pen_up(&c->strokes);
        c->pen = 0;
        c->armed = 1;
        c->up_at = now;
        return 0;
    default:
        return 0;
    }
}

uint8_t canvas_due(canvas_t *c, uint32_t now)
{
    if (!c->armed || c->pen || (uint32_t)(now - c->up_at) < CANVAS_PAUSE_MS) return 0;
    c->armed = 0;
    return 1;
}
