/*
 * Handwriting arithmetic trainer - JKIT-128-1 (ATmega128) + 2.4" ILI9341 touch shield
 */
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include "board.h"
#include "board_init.h"
#include "systick.h"
#include "io.h"
#include "uart.h"
#include "lcd.h"
#include "sounds.h"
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
    sei();

    LOG("\nHandwriting trainer " FW_VERSION "\n");
    lcd_status_t st = lcd_init();
    LOG("LCD id=%04X tries=%u pwr=%02X\n", lcd_id(), lcd_init_tries(), lcd_power_mode());
    if (st != LCD_OK) fatal_lcd(st);

    sound_play(SND_START);
    ui_layout_preview();

    for (;;) {
        sw_poll();
        if (sw_take_presses()) sound_play(SND_CLICK);
    }
}
