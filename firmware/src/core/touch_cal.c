#include "touch_cal.h"

/* minimum |D|: raw triangle area * 2 must be at least this (raw units^2) */
#define MIN_DIVIDER 20000L

uint8_t touch_cal_solve(touch_cal_t *cal, const point_t raw[3], const point_t screen[3])
{
    int64_t xr0 = raw[0].x, xr1 = raw[1].x, xr2 = raw[2].x;
    int64_t yr0 = raw[0].y, yr1 = raw[1].y, yr2 = raw[2].y;
    int64_t xs0 = screen[0].x, xs1 = screen[1].x, xs2 = screen[2].x;
    int64_t ys0 = screen[0].y, ys1 = screen[1].y, ys2 = screen[2].y;

    int64_t d = (xr0 - xr2) * (yr1 - yr2) - (xr1 - xr2) * (yr0 - yr2);
    if (d > -MIN_DIVIDER && d < MIN_DIVIDER) return 0;

    cal->d = (int32_t)d;
    cal->a = (int32_t)((xs0 - xs2) * (yr1 - yr2) - (xs1 - xs2) * (yr0 - yr2));
    cal->b = (int32_t)((xr0 - xr2) * (xs1 - xs2) - (xs0 - xs2) * (xr1 - xr2));
    cal->c = (int32_t)(yr0 * (xr2 * xs1 - xr1 * xs2) + yr1 * (xr0 * xs2 - xr2 * xs0) + yr2 * (xr1 * xs0 - xr0 * xs1));
    cal->e = (int32_t)((ys0 - ys2) * (yr1 - yr2) - (ys1 - ys2) * (yr0 - yr2));
    cal->f = (int32_t)((xr0 - xr2) * (ys1 - ys2) - (ys0 - ys2) * (xr1 - xr2));
    cal->g = (int32_t)(yr0 * (xr2 * ys1 - xr1 * ys2) + yr1 * (xr0 * ys2 - xr2 * ys0) + yr2 * (xr1 * ys0 - xr0 * ys1));
    return 1;
}

static int16_t div_round(int64_t n, int64_t d)
{
    if (d < 0) { n = -n; d = -d; }
    int64_t q = (n >= 0) ? (n + d / 2) / d : -((-n + d / 2) / d);
    if (q > 32767) q = 32767;
    if (q < -32768) q = -32768;
    return (int16_t)q;
}

point_t touch_cal_map(const touch_cal_t *cal, int16_t ra, int16_t rb)
{
    point_t p;
    p.x = div_round((int64_t)cal->a * ra + (int64_t)cal->b * rb + cal->c, cal->d);
    p.y = div_round((int64_t)cal->e * ra + (int64_t)cal->f * rb + cal->g, cal->d);
    return p;
}

uint8_t touch_cal_valid(const touch_cal_t *cal)
{
    return cal->d <= -MIN_DIVIDER || cal->d >= MIN_DIVIDER;
}
