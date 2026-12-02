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
        p.x = clamp(p.x, 0, LCD_W - 1);
        p.y = clamp(p.y, 0, LCD_H - 1);
    }
    return touch_track_update(&track, pressed, p.x, p.y, e);
}
