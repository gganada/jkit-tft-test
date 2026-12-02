/* Screen transitions through the touch buttons of every screen. */
#include "test.h"
#include "sim.h"
#include "sim_scenes.h"
#include "ui.h"

#define HOME_BTN 282, 19

SUITE(nav)
{
    sim_reset(0);
    ui_init(SCR_HOME);
    CHECK_EQ(ui_current(), SCR_HOME);

    /* home -> level -> home */
    sim_tap(89, 128);
    CHECK_EQ(ui_current(), SCR_LEVEL);
    sim_tap(HOME_BTN);
    CHECK_EQ(ui_current(), SCR_HOME);

    /* home -> calculator -> home */
    sim_tap(231, 128);
    CHECK_EQ(ui_current(), SCR_CALC);
    sim_tap(HOME_BTN);
    CHECK_EQ(ui_current(), SCR_HOME);

    /* home -> tools -> each tool -> home */
    sim_tap(42, 219);
    CHECK_EQ(ui_current(), SCR_TOOLS);
    sim_tap(87, 82);
    CHECK_EQ(ui_current(), SCR_COLLECT);
    sim_tap(HOME_BTN);
    CHECK_EQ(ui_current(), SCR_HOME);
    sim_tap(42, 219);
    sim_tap(232, 82);
    CHECK_EQ(ui_current(), SCR_UART_IN);
    sim_tap(HOME_BTN);
    sim_tap(42, 219);
    sim_tap(232, 158);
    CHECK_EQ(ui_current(), SCR_INFO);
    sim_tap(HOME_BTN);
    sim_tap(42, 219);
    sim_tap(HOME_BTN);
    CHECK_EQ(ui_current(), SCR_HOME);

    /* each level starts the problem screen */
    for (int level = 0; level < 3; level++) {
        sim_tap(89, 128);
        CHECK_EQ(ui_current(), SCR_LEVEL);
        sim_tap(160, 71 + 62 * level);
        CHECK_EQ(ui_current(), SCR_QUIZ);
        sim_tap(HOME_BTN);
        CHECK_EQ(ui_current(), SCR_HOME);
    }

    /* a tap outside every button does nothing */
    sim_tap(160, 60);
    CHECK_EQ(ui_current(), SCR_HOME);

    /* dragging off a button cancels it */
    touch_evt_t e = { TOUCH_DOWN, 89, 128 };
    ui_pen_event(&e);
    e = (touch_evt_t){ TOUCH_MOVE, 200, 230 };
    ui_pen_event(&e);
    e = (touch_evt_t){ TOUCH_UP, 200, 230 };
    ui_pen_event(&e);
    CHECK_EQ(ui_current(), SCR_HOME);

    CHECK_EQ(sim_errors, 0);
}
