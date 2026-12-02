#include <math.h>
#include "test.h"
#include "touch_cal.h"

/* screen -> raw model of a panel: raw = M * (x, y) + t, M may swap/mirror axes */
typedef struct { double m00, m01, m10, m11, t0, t1; } panel_t;

static point_t to_raw(const panel_t *p, double x, double y, double noise_a, double noise_b)
{
    point_t r;
    r.x = (int16_t)lround(p->m00 * x + p->m01 * y + p->t0 + noise_a);
    r.y = (int16_t)lround(p->m10 * x + p->m11 * y + p->t1 + noise_b);
    return r;
}

static void check_panel(const panel_t *p, double noise, int tol)
{
    static const point_t targets[3] = { { 30, 30 }, { 290, 120 }, { 160, 210 } };
    point_t raw[3];
    for (int i = 0; i < 3; i++)
        raw[i] = to_raw(p, targets[i].x, targets[i].y, (i & 1) ? noise : -noise, (i & 2) ? noise : -noise);

    touch_cal_t cal;
    CHECK_EQ(touch_cal_solve(&cal, raw, targets), 1);
    CHECK(touch_cal_valid(&cal));

    /* the targets map back exactly enough */
    for (int i = 0; i < 3; i++) {
        point_t s = touch_cal_map(&cal, raw[i].x, raw[i].y);
        CHECK_NEAR(s.x, targets[i].x, 1);
        CHECK_NEAR(s.y, targets[i].y, 1);
    }
    /* every other screen position, including the corners */
    int worst = 0;
    for (int y = 0; y < 240; y += 8)
        for (int x = 0; x < 320; x += 8) {
            point_t r = to_raw(p, x, y, 0, 0);
            point_t s = touch_cal_map(&cal, r.x, r.y);
            int e = abs(s.x - x) > abs(s.y - y) ? abs(s.x - x) : abs(s.y - y);
            if (e > worst) worst = e;
        }
    CHECK(worst <= tol);
}

SUITE(touch_cal)
{
    /* plain scaling, ~3 raw counts per pixel */
    panel_t straight = { 2.9, 0, 0, 3.6, 80, 60 };
    /* axes swapped and mirrored (panel A runs along screen y, reversed) */
    panel_t swapped = { 0, -3.7, 2.8, 0, 950, 110 };
    /* slightly rotated and skewed */
    panel_t rotated = { 2.8, 0.15, -0.2, 3.5, 100, 140 };

    check_panel(&straight, 0, 1);
    check_panel(&swapped, 0, 1);
    check_panel(&rotated, 0, 1);
    /* +-2 raw counts of noise on the calibration presses: still within 3 px */
    check_panel(&swapped, 2, 3);

    /* collinear presses cannot be solved */
    touch_cal_t cal;
    point_t raw_line[3] = { { 100, 100 }, { 500, 500 }, { 900, 900 } };
    point_t scr[3] = { { 30, 30 }, { 290, 120 }, { 160, 210 } };
    CHECK_EQ(touch_cal_solve(&cal, raw_line, scr), 0);

    /* an all-zero (blank) calibration is not valid */
    touch_cal_t zero = { 0, 0, 0, 0, 0, 0, 0 };
    CHECK_EQ(touch_cal_valid(&zero), 0);
}
