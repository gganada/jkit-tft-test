/* Pen service with raw values measured on the kit (UART log of the calibration):
 * the calibration solved from them maps the check target correctly, and a
 * contact on the border of the touch film (raw 12,12, outside the top-right
 * corner) produces no pen event instead of a touch on the screen corner. */
#include "test.h"
#include "sim.h"
#include "pen.h"
#include "touch.h"

extern touch_raw_t sim_touch;
extern uint8_t sim_touch_pressed;
extern uint32_t sim_now;

static uint8_t poll_n(uint8_t n, touch_evt_t *last)
{
    uint8_t events = 0;
    for (uint8_t i = 0; i < n; i++) {
        sim_now += PEN_SAMPLE_MS;
        touch_evt_t e;
        if (pen_poll(&e)) {
            *last = e;
            events++;
        }
    }
    return events;
}

SUITE(pen)
{
    sim_reset(0);
    static const point_t raw[3] = { { 804, 217 }, { 143, 496 }, { 481, 815 } };
    static const point_t scr[3] = { { 30, 30 }, { 290, 120 }, { 160, 210 } };
    touch_cal_t cal;
    CHECK(touch_cal_solve(&cal, raw, scr));
    point_t chk = touch_cal_map(&cal, 141, 799);         /* check target (290, 210) on the kit */
    CHECK(chk.x >= 280 && chk.x <= 300 && chk.y >= 200 && chk.y <= 220);

    point_t border = touch_cal_map(&cal, 12, 12);
    CHECK(border.x > LCD_W + PEN_EDGE_MARGIN || border.y < -PEN_EDGE_MARGIN);
    CHECK(!pen_on_screen(border));
    CHECK(pen_on_screen((point_t){ -PEN_EDGE_MARGIN, LCD_H + PEN_EDGE_MARGIN - 1 }));
    CHECK(!pen_on_screen((point_t){ LCD_W + PEN_EDGE_MARGIN, 100 }));

    pen_set_calibration(&cal);
    pen_init();
    touch_evt_t e = { TOUCH_NONE, 0, 0 };

    /* film border pressed: nothing happens */
    sim_touch = (touch_raw_t){ 12, 12, 38 };
    sim_touch_pressed = 1;
    CHECK_EQ(poll_n(20, &e), 0);

    /* pen on the screen: down at the target */
    sim_touch = (touch_raw_t){ 481, 815, 45 };
    CHECK_EQ(poll_n(4, &e), 1);
    CHECK_EQ(e.type, TOUCH_DOWN);
    CHECK(e.x >= 150 && e.x <= 170 && e.y >= 200 && e.y <= 220);

    /* the contact moves to the film border: the stroke ends there, no jump to the corner */
    sim_touch = (touch_raw_t){ 12, 12, 38 };
    CHECK_EQ(poll_n(10, &e), 1);
    CHECK_EQ(e.type, TOUCH_UP);
    CHECK(e.x >= 150 && e.x <= 170);

    sim_touch_pressed = 0;
    CHECK_EQ(poll_n(10, &e), 0);
}
