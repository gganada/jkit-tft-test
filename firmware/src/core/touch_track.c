#include <string.h>
#include "touch_track.h"

void touch_track_init(touch_track_t *t)
{
    memset(t, 0, sizeof(*t));
}

static int16_t absdiff(int16_t a, int16_t b) { return a > b ? (int16_t)(a - b) : (int16_t)(b - a); }

static uint8_t emit(touch_evt_t *e, touch_evt_type_t type, int16_t x, int16_t y)
{
    e->type = type;
    e->x = x;
    e->y = y;
    return 1;
}

uint8_t touch_track_update(touch_track_t *t, uint8_t pressed, int16_t x, int16_t y, touch_evt_t *e)
{
    if (!pressed) {
        t->pressed_run = 0;
        t->jump_run = 0;
        if (t->down && ++t->released_run >= TT_UP_SAMPLES) {
            t->down = 0;
            t->released_run = 0;
            return emit(e, TOUCH_UP, t->x, t->y);
        }
        return 0;
    }

    t->released_run = 0;
    if (!t->down) {
        if (++t->pressed_run >= TT_DOWN_SAMPLES) {
            t->down = 1;
            t->pressed_run = 0;
            t->x = x;
            t->y = y;
            return emit(e, TOUCH_DOWN, x, y);
        }
        return 0;
    }

    if (absdiff(x, t->x) > TT_JUMP_PX || absdiff(y, t->y) > TT_JUMP_PX) {
        if (++t->jump_run < 2) return 0;        /* first outlier: ignore */
    }
    t->jump_run = 0;
    if (x == t->x && y == t->y) return 0;
    t->x = x;
    t->y = y;
    return emit(e, TOUCH_MOVE, x, y);
}
