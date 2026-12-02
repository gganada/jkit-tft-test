#include "sim.h"
#include "sim_scenes.h"
#include "calib.h"
#include "ui.h"
#include "io.h"

extern uint32_t sim_now;

void sim_tap(int x, int y)
{
    touch_evt_t e = { TOUCH_DOWN, (int16_t)x, (int16_t)y };
    ui_pen_event(&e);
    e.type = TOUCH_UP;
    ui_pen_event(&e);
}

void sim_write(const int *xy, int n)
{
    for (int i = 0; i < n; i++) {
        touch_evt_t e = { i == 0 ? TOUCH_DOWN : TOUCH_MOVE, (int16_t)xy[2 * i], (int16_t)xy[2 * i + 1] };
        sim_now += 10;
        ui_pen_event(&e);
        ui_tick(sim_now);
    }
    touch_evt_t up = { TOUCH_UP, (int16_t)xy[2 * n - 2], (int16_t)xy[2 * n - 1] };
    ui_pen_event(&up);
}

void sim_wait(unsigned ms)
{
    for (unsigned i = 0; i < ms; i += 10) {
        sim_now += 10;
        ui_tick(sim_now);
    }
}

void sim_press(unsigned char switches)
{
    ui_switches(switches);
}

static void calib_first(void) { calib_draw(0); }
static void home(void)  { ui_init(SCR_HOME); }
static void level(void) { ui_init(SCR_LEVEL); }
static void tools(void) { ui_init(SCR_TOOLS); }

const sim_scene_t sim_scenes[] = {
    { "calib", calib_first },
    { "home", home },
    { "level", level },
    { "tools", tools },
};
const size_t sim_scene_count = sizeof(sim_scenes) / sizeof(sim_scenes[0]);
