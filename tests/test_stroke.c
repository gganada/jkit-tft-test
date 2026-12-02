#include "test.h"
#include "stroke.h"
#include "canvas.h"

static stroke_buf_t s;

SUITE(stroke)
{
    int16_t x0, y0, x1, y1;

    stroke_clear(&s);
    CHECK_EQ(stroke_bbox(&s, &x0, &y0, &x1, &y1), 0);

    /* packing and clamping */
    stroke_add(&s, 300, 100);
    CHECK_EQ(stroke_x(s.pts[0]), 300);
    CHECK_EQ(stroke_y(s.pts[0]), 100);
    stroke_add(&s, 999, -5);                     /* clamped to the packable range */
    CHECK_EQ(stroke_x(s.pts[1]), STROKE_MAX_X);
    CHECK_EQ(stroke_y(s.pts[1]), 0);

    /* samples closer than STROKE_MIN_STEP are not stored */
    stroke_clear(&s);
    stroke_add(&s, 10, 10);
    stroke_add(&s, 11, 11);
    CHECK_EQ(s.n, 1);
    stroke_add(&s, 12, 10);
    CHECK_EQ(s.n, 2);

    /* pen-up marks: one per stroke, never doubled */
    stroke_pen_up(&s);
    stroke_pen_up(&s);
    CHECK_EQ(s.n, 3);
    CHECK(stroke_is_up(s.pts[2]));
    stroke_add(&s, 50, 60);
    CHECK_EQ(stroke_point_count(&s), 3);
    CHECK_EQ(stroke_bbox(&s, &x0, &y0, &x1, &y1), 1);
    CHECK_EQ(x0, 10); CHECK_EQ(y0, 10); CHECK_EQ(x1, 50); CHECK_EQ(y1, 60);

    /* overflow: the buffer is thinned instead of losing the end of the writing */
    stroke_clear(&s);
    for (int i = 0; i < 400; i++) stroke_add(&s, (int16_t)(i % 2 ? 20 : 10), (int16_t)(i % 120));
    stroke_pen_up(&s);
    for (int i = 0; i < 400; i++) stroke_add(&s, (int16_t)(100 + i % 200), (int16_t)(i % 2 ? 5 : 9));
    stroke_pen_up(&s);
    CHECK(s.n <= STROKE_MAX_POINTS);
    CHECK(s.compactions > 0);
    /* both strokes and their pen-up marks survive; the last stroke ends where it ended */
    int marks = 0;
    for (uint16_t i = 0; i < s.n; i++) marks += stroke_is_up(s.pts[i]);
    CHECK_EQ(marks, 2);
    CHECK(stroke_is_up(s.pts[s.n - 1]));
    CHECK_EQ(stroke_x(s.pts[s.n - 2]), 100 + 399 % 200);
    CHECK_EQ(stroke_x(s.pts[0]), 10);
}

/* ---------------- canvas session ---------------- */
SUITE(canvas)
{
    static canvas_t c;
    seg_t seg;
    touch_evt_t e;

    canvas_init(&c, 10, 94, 300, 116);
    CHECK(canvas_empty(&c));

    /* a stroke must start inside */
    e = (touch_evt_t){ TOUCH_DOWN, 5, 100 };
    CHECK_EQ(canvas_handle(&c, &e, 0, &seg), 0);
    e = (touch_evt_t){ TOUCH_MOVE, 50, 120 };
    CHECK_EQ(canvas_handle(&c, &e, 5, &seg), 0);
    CHECK(canvas_empty(&c));

    /* inside: dot, then segments */
    e = (touch_evt_t){ TOUCH_DOWN, 100, 150 };
    CHECK_EQ(canvas_handle(&c, &e, 100, &seg), 1);
    CHECK_EQ(seg.x0, 100); CHECK_EQ(seg.x1, 100);
    e = (touch_evt_t){ TOUCH_MOVE, 110, 160 };
    CHECK_EQ(canvas_handle(&c, &e, 105, &seg), 1);
    CHECK_EQ(seg.x0, 100); CHECK_EQ(seg.y1, 160);
    CHECK_EQ(c.strokes.n, 2);
    /* leaving the canvas: clamped to the inside */
    e = (touch_evt_t){ TOUCH_MOVE, 400, 300 };
    CHECK_EQ(canvas_handle(&c, &e, 110, &seg), 1);
    CHECK_EQ(seg.x1, 10 + 300 - 1 - CANVAS_INSET);
    CHECK_EQ(seg.y1, 94 + 116 - 1 - CANVAS_INSET);

    /* not due while writing or before the pause */
    CHECK_EQ(canvas_due(&c, 5000), 0);
    e = (touch_evt_t){ TOUCH_UP, 0, 0 };
    CHECK_EQ(canvas_handle(&c, &e, 1000, &seg), 0);
    CHECK_EQ(canvas_due(&c, 1999), 0);

    /* another stroke within the pause re-arms the timer */
    e = (touch_evt_t){ TOUCH_DOWN, 120, 150 };
    canvas_handle(&c, &e, 1500, &seg);
    CHECK_EQ(canvas_due(&c, 2600), 0);
    e = (touch_evt_t){ TOUCH_UP, 0, 0 };
    canvas_handle(&c, &e, 1600, &seg);
    CHECK_EQ(canvas_due(&c, 2599), 0);
    CHECK_EQ(canvas_due(&c, 2600), 1);
    CHECK_EQ(canvas_due(&c, 3000), 0);           /* reported once */

    canvas_clear(&c);
    CHECK(canvas_empty(&c));
}
