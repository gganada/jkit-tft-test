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

    /* touch check: draw inside the canvas, SW1 clears it */
    int16_t lx = -1, ly = -1;
    for (;;) {
        sw_poll();
        if (sw_take_presses() & SW1) {
            ui_layout_preview();
            sound_play(SND_CLICK);
        }
        touch_evt_t e;
        if (pen_poll(&e)) {
            uint8_t inside = e.x > 13 && e.x < 306 && e.y > 113 && e.y < 206;
            if (e.type == TOUCH_DOWN && inside) {
                lx = e.x; ly = e.y;
                gfx_thick_line(lx, ly, lx, ly, 1, C_INK);
            } else if (e.type == TOUCH_MOVE && inside && lx >= 0) {
                gfx_thick_line(lx, ly, e.x, e.y, 1, C_INK);
                lx = e.x; ly = e.y;
            } else {
                lx = -1;
            }
        }
    }
}
