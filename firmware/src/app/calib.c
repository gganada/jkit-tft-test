#include <stdlib.h>
#include "compat.h"
#include "board.h"
#include "lcd.h"
#include "gfx.h"
#include "theme.h"
#include "systick.h"
#include "touch.h"
#include "nvm.h"
#include "store.h"
#include "uart.h"
#include "sounds.h"
#include "pen.h"
#include "calib.h"

#define CAL_VERSION 1

typedef struct {
    touch_cal_t cal;
    uint8_t rotation;           /* calibration is only valid for this LCD orientation */
} cal_record_t;

/* three spread-out targets + a check target near the remaining corner */
static const point_t targets[CALIB_STEPS] = { { 30, 30 }, { 290, 120 }, { 160, 210 }, { 290, 210 } };

#define SAMPLES      16
#define MAX_SPREAD   24          /* raw units: larger = the pen moved or the contact was poor */

uint8_t calib_load(void)
{
    cal_record_t rec;
    if (!nvm_load(EE_ADDR_TOUCH_CAL, EE_MAGIC_TOUCH_CAL, CAL_VERSION, &rec, sizeof(rec))) return 0;
    if (rec.rotation != LCD_ROTATION || !touch_cal_valid(&rec.cal)) return 0;
    pen_set_calibration(&rec.cal);
    return 1;
}

static void crosshair(int16_t x, int16_t y, uint16_t c)
{
    lcd_fill_rect(x - 12, y, 25, 1, c);
    lcd_fill_rect(x, y - 12, 1, 25, c);
    gfx_rect(x - 3, y - 3, 7, 7, 1, c);
}

static void message_P(const char *s, uint16_t color)
{
    gfx_text_box_P((rect_t){ 40, 112, 240, 22 }, &font_16b, s, ALIGN_CENTER, color, C_BG);
}

void calib_draw(uint8_t step)
{
    char buf[8] = { (char)('1' + step), ' ', '/', ' ', (char)('0' + CALIB_STEPS), 0 };
    lcd_fill_screen(C_BG);
    gfx_text_box_P((rect_t){ 60, 56, 200, 24 }, &font_16b, PSTR("터치 보정"), ALIGN_CENTER, C_TEXT, C_BG);
    gfx_text_box_P((rect_t){ 20, 82, 280, 20 }, &font_12, PSTR("+ 가운데를 펜으로 눌렀다가 떼세요"),
                   ALIGN_CENTER, C_MUTED, C_BG);
    gfx_text_box((rect_t){ 130, 150, 60, 20 }, &font_12, buf, ALIGN_CENTER, C_MUTED, C_BG);
    crosshair(targets[step].x, targets[step].y, C_BAD);
}

/* waits for a steady press; returns the averaged raw position */
static point_t collect(void)
{
    touch_raw_t r;
    for (;;) {
        /* pen must be lifted first */
        uint32_t t = millis();
        while ((uint32_t)(millis() - t) < 150) {
            if (touch_sample(&r)) t = millis();
        }
        while (!touch_sample(&r))
            ;
        delay_ms(60);                                   /* let the contact settle */

        uint32_t sa = 0, sb = 0;
        uint16_t amin = 0xFFFF, amax = 0, bmin = 0xFFFF, bmax = 0;
        uint8_t n;
        for (n = 0; n < SAMPLES; n++) {
            if (!touch_sample(&r)) break;
            sa += r.a; sb += r.b;
            if (r.a < amin) amin = r.a;
            if (r.a > amax) amax = r.a;
            if (r.b < bmin) bmin = r.b;
            if (r.b > bmax) bmax = r.b;
            delay_ms(5);
        }
        if (n == SAMPLES && amax - amin <= MAX_SPREAD && bmax - bmin <= MAX_SPREAD) {
            sound_play(SND_CLICK);
            return (point_t){ (int16_t)(sa / SAMPLES), (int16_t)(sb / SAMPLES) };
        }
        sound_play(SND_RETRY);                          /* unsteady: same target again */
    }
}

void calib_run(void)
{
    for (;;) {
        point_t raw[CALIB_STEPS];
        for (uint8_t i = 0; i < CALIB_STEPS; i++) {
            calib_draw(i);
            raw[i] = collect();
            LOG("cal %u: raw %d,%d\n", i, raw[i].x, raw[i].y);
        }

        cal_record_t rec = { .rotation = LCD_ROTATION };
        if (touch_cal_solve(&rec.cal, raw, targets)) {
            point_t p = touch_cal_map(&rec.cal, raw[3].x, raw[3].y);
            int16_t ex = (int16_t)abs(p.x - targets[3].x), ey = (int16_t)abs(p.y - targets[3].y);
            LOG("cal check: %d,%d (error %d,%d)\n", p.x, p.y, ex, ey);
            if (ex <= CALIB_MAX_ERROR && ey <= CALIB_MAX_ERROR) {
                nvm_save(EE_ADDR_TOUCH_CAL, EE_MAGIC_TOUCH_CAL, CAL_VERSION, &rec, sizeof(rec));
                pen_set_calibration(&rec.cal);
                lcd_fill_screen(C_BG);
                message_P(PSTR("보정 완료"), C_OK);
                sound_play(SND_CORRECT);
                delay_ms(800);
                return;
            }
        }
        lcd_fill_screen(C_BG);
        message_P(PSTR("오차가 커서 다시 보정합니다"), C_BAD);
        sound_play(SND_ERROR);
        delay_ms(1500);
    }
}
