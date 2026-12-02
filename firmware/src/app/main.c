/*
 * Handwriting arithmetic trainer - JKIT-128-1 (ATmega128) + 2.4" ILI9341 touch shield
 */
#include <avr/interrupt.h>
#include <stdio.h>
#include "board.h"
#include "board_init.h"
#include "systick.h"
#include "io.h"
#include "uart.h"
#include "adc.h"
#include "perf.h"
#include "lcd.h"
#include "gfx.h"
#include "theme.h"
#include "sounds.h"
#include "pen.h"
#include "calib.h"
#include "ui_preview.h"
#include "canvas.h"
#include "preprocess.h"
#include "mlp.h"
#include "recog.h"

/* LCD did not come up: blink a code on the LEDs forever and keep reporting */
static void fatal_lcd(lcd_status_t st)
{
    uint8_t a = (st == LCD_ERR_ID) ? 0x0F : 0x55;
    sound_play(SND_ERROR);
    for (uint8_t n = 0;; n++) {
        led_set((n & 1) ? (uint8_t)~a : a);
        if ((n & 7) == 0)
            LOG("LCD error %u: id=%04X pwr=%02X\n", st, lcd_id(), lcd_power_mode());
        delay_ms(250);
    }
}

static uint8_t work[PP_WORK_BYTES];

static void show_result(const uint8_t *img, const recog_result_t *r)
{
    gfx_gray_image(LCD_W - 2 * PP_SIZE - 4, 40, img, PP_SIZE, PP_SIZE, 2);
    rect_t box = { 10, 214, 150, 22 };
    lcd_fill_rect(box.x, box.y, box.w, box.h, C_BG);
    uint8_t ok = r->status == RECOG_OK;
    int16_t x = gfx_text_P(box.x, box.y + 2, &font_16b, ok ? recog_text_P(r->cls) : PSTR("?"),
                           ok ? C_TEXT : C_BAD, C_BG);
    char pct[8];
    snprintf(pct, sizeof(pct), " %u%%", r->prob_pct);
    gfx_text(x, box.y + 2, &font_16b, pct, C_MUTED, C_BG);
}

int main(void)
{
    board_init_early();
    systick_init();
    io_init();
    uart_init();
    adc_init();
    perf_init();
    sei();

    LOG("\nHandwriting trainer " FW_VERSION ", model " MODEL_ID "\n");
    lcd_status_t st = lcd_init();
    LOG("LCD id=%04X tries=%u pwr=%02X\n", lcd_id(), lcd_init_tries(), lcd_power_mode());
    if (st != LCD_OK) fatal_lcd(st);

    pen_init();
    uint8_t forced = (sw_raw() & (SW1 | SW2)) == (SW1 | SW2);
    if (forced || !calib_load()) {
        if (forced) LOG("calibration requested\n");
        else        LOG("no calibration stored\n");
        calib_run();
    }

    /* the kernel must give the TFLite reference logits on the built-in vectors */
    uint32_t t0 = perf_ticks();
    uint8_t bad = mlp_selftest(work);
    LOG("model self-test: %u mismatches, %lu us\n", bad, (unsigned long)perf_us_since(t0));

    sound_play(bad ? SND_ERROR : SND_START);
    ui_layout_preview();
    gfx_text_box_P((rect_t){ 120, 6, 124, 26 }, &font_12, bad ? PSTR("모델 자가 진단 실패") : PSTR("모델 자가 진단 통과"),
                   ALIGN_LEFT, bad ? C_BAD : C_OK, C_BG);

    /* pipeline check (until the real screens exist): write in the canvas; 1 s after
       lifting the pen the 28x28 input and the recognized character appear; SW1 clears */
    static canvas_t cv;
    canvas_init(&cv, 11, 95, 298, 114);
    for (;;) {
        sw_poll();
        if (sw_take_presses() & SW1) {
            ui_layout_preview();
            canvas_clear(&cv);
            sound_play(SND_CLICK);
        }
        touch_evt_t e;
        seg_t sg;
        if (pen_poll(&e) && canvas_handle(&cv, &e, millis(), &sg))
            gfx_thick_line(sg.x0, sg.y0, sg.x1, sg.y1, 1, C_INK);
        if (canvas_due(&cv, millis())) {
            uint32_t a = perf_ticks();
            const uint8_t *img = preprocess(&cv.strokes, work);
            uint32_t b = perf_ticks();
            if (img) {
                recog_result_t r;
                recog_image(img, MASK_ALL, &r);
                uint32_t c = perf_ticks();
                show_result(img, &r);
                LOG("class %u (%u%%, %s) preprocess %lu us, mlp %lu us, %u points\n", r.cls, r.prob_pct,
                    r.status == RECOG_OK ? "ok" : "unsure",
                    (unsigned long)((b - a) * PERF_US_PER_TICK), (unsigned long)((c - b) * PERF_US_PER_TICK),
                    stroke_point_count(&cv.strokes));
            }
            canvas_clear(&cv);
        }
    }
}
