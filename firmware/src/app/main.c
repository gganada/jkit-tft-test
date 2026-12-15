/*
 * Handwriting arithmetic trainer - JKIT-128-1 (ATmega128) + 2.4" ILI9341 touch shield
 *
 * Boot: shield pins stay Hi-Z for 1 s, LCD init, wiring check (UART log), touch
 * calibration (if none is stored or SW1+SW2 are held), model self-test, then
 * the screen loop.
 */
#include <avr/interrupt.h>
#include "board.h"
#include "board_init.h"
#include "systick.h"
#include "io.h"
#include "uart.h"
#include "adc.h"
#include "perf.h"
#include "stackmon.h"
#include "lcd.h"
#include "sounds.h"
#include "pen.h"
#include "calib.h"
#include "wiring.h"
#include "mlp.h"
#include "writepad.h"
#include "app.h"
#include "records.h"
#include "ui.h"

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
    perf_init();
    sei();

    LOG("\nHandwriting trainer " FW_VERSION ", model " MODEL_ID "\n");
    lcd_status_t st = lcd_init();
    LOG("LCD id=%04X tries=%u pwr=%02X\n", lcd_id(), lcd_init_tries(), lcd_power_mode());
    if (st != LCD_OK) fatal_lcd(st);

    pen_init();
    calib_log_touch("boot");
    wiring_boot_check();
    uint8_t forced = (sw_raw() & (SW1 | SW2)) == (SW1 | SW2);
    if (forced || !calib_load()) {
        if (forced) LOG("calibration requested\n");
        else        LOG("no calibration stored\n");
        calib_run();
    }

    /* the kernel must reproduce the TFLite reference logits (built-in vectors) */
    uint32_t t0 = perf_ticks();
    app_status.selftest_bad = mlp_selftest(wp_work());
    app_status.selftest_us = perf_us_since(t0);
    LOG("model self-test: %u mismatches, %lu us\n", app_status.selftest_bad, (unsigned long)app_status.selftest_us);

    records_load();
    LOG("sram: static %u B, free region %u B\n", ram_static_bytes(), ram_free_region());
    sound_play(app_status.selftest_bad ? SND_ERROR : SND_START);
    ui_init(SCR_HOME);

    for (;;) {
        sw_poll();
        uint8_t presses = sw_take_presses();
        if (presses) ui_switches(presses);
        touch_evt_t e;
        if (pen_poll(&e)) ui_pen_event(&e);
        ui_tick(millis());
    }
}
