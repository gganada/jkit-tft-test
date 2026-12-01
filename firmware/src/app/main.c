/*
 * Handwriting arithmetic trainer - JKIT-128-1 (ATmega128) + 2.4" ILI9341 touch shield
 */
#include <avr/interrupt.h>
#include "board.h"
#include "board_init.h"
#include "systick.h"
#include "io.h"
#include "uart.h"
#include "sounds.h"

int main(void)
{
    board_init_early();
    systick_init();
    io_init();
    uart_init();
    sei();

    LOG("\nHandwriting trainer " FW_VERSION "\n");
    sound_play(SND_START);

    uint8_t leds = 0;
    for (;;) {
        sw_poll();
        uint8_t p = sw_take_presses();
        if (p & SW1) { leds = (uint8_t)((leds << 1) | 1); sound_play(SND_CLICK); LOG("SW1\n"); }
        if (p & SW2) { leds = 0; sound_play(SND_CLICK); LOG("SW2\n"); }
        led_set(leds);
    }
}
