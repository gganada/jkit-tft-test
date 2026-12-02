/*
 * Handwriting arithmetic trainer - JKIT-128-1 (ATmega128) + 2.4" ILI9341 touch shield
 */
#include <avr/interrupt.h>
#include "board.h"
#include "board_init.h"
#include "systick.h"
#include "io.h"
#include "uart.h"
#include "adc.h"
#include "lcd.h"
#include "gfx.h"
#include "theme.h"
#include "sounds.h"
#include "pen.h"
#include "calib.h"
#include "ui_preview.h"
#include "canvas.h"
#include "preprocess.h"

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

int main(void)
{
    board_init_early();
    systick_init();
    io_init();
    uart_init();
    adc_init();
    sei();

    LOG("\nHandwriting trainer " FW_VERSION "\n");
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

    sound_play(SND_START);
    ui_layout_preview();

    /* pipeline check (until the real screens exist): write in the canvas,
       1 s after lifting the pen the 28x28 input image appears top right; SW1 clears */
    static canvas_t cv;
    static uint8_t work[PP_WORK_BYTES];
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
            const uint8_t *img = preprocess(&cv.strokes, work);
            if (img) gfx_gray_image(LCD_W - 2 * PP_SIZE - 4, 40, img, PP_SIZE, PP_SIZE, 2);
            LOG("strokes: %u points, %u compactions\n", stroke_point_count(&cv.strokes), cv.strokes.compactions);
            canvas_clear(&cv);
        }
    }
}
