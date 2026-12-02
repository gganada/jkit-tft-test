#include "board.h"
#include "systick.h"
#include "touch.h"
#include "pen.h"

static touch_cal_t cal;
static touch_track_t track;
static uint32_t last_sample;

void pen_init(void)
{
    touch_track_init(&track);
    last_sample = millis();
}

void pen_set_calibration(const touch_cal_t *c) { cal = *c; }

void pen_reset(void) { touch_track_init(&track); }

static int16_t clamp(int16_t v, int16_t lo, int16_t hi) { return v < lo ? lo : (v > hi ? hi : v); }

/* A contact that maps well outside the screen is on the border of the touch
 * film (a hand holding the board, the bezel pressing the film), not the pen:
 * it is treated as no touch instead of being pulled onto the screen edge.
 * Within the margin (calibration tolerance) points are clamped to the screen. */
uint8_t pen_on_screen(point_t p)
{
    return p.x >= -PEN_EDGE_MARGIN && p.x < LCD_W + PEN_EDGE_MARGIN &&
           p.y >= -PEN_EDGE_MARGIN && p.y < LCD_H + PEN_EDGE_MARGIN;
}

uint8_t pen_poll(touch_evt_t *e)
{
    uint32_t now = millis();
    if ((uint32_t)(now - last_sample) < PEN_SAMPLE_MS) return 0;
    last_sample = now;

    touch_raw_t r;
    uint8_t pressed = touch_sample(&r);
    point_t p = { 0, 0 };
    if (pressed) {
        p = touch_cal_map(&cal, (int16_t)r.a, (int16_t)r.b);
        if (pen_on_screen(p)) {
            p.x = clamp(p.x, 0, LCD_W - 1);
            p.y = clamp(p.y, 0, LCD_H - 1);
        } else {
            pressed = 0;
        }
    }
    return touch_track_update(&track, pressed, p.x, p.y, e);
}
