/*
 * hal_sim.c - PC stand-ins for the AVR-only HAL pieces used by app/ code, so
 * the app modules compile and their screens render in the simulator.
 */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "systick.h"
#include "io.h"
#include "uart.h"
#include "touch.h"
#include "nvm.h"
#include "store.h"
#include "sounds.h"
#include "sim.h"

/* time advances only when the simulator says so */
uint32_t sim_now;
uint32_t millis(void) { return sim_now; }
void delay_ms(uint16_t ms) { sim_now += ms; }

/* LEDs, switches, buzzer */
static uint8_t leds;
uint8_t sim_switches, sim_presses;
void led_set(uint8_t m) { leds = m; }
uint8_t led_get(void) { return leds; }
uint8_t sw_raw(void) { return sim_switches; }
void sw_poll(void) {}
uint8_t sw_state(void) { return sim_switches; }
uint8_t sw_take_presses(void) { uint8_t p = sim_presses; sim_presses = 0; return p; }
int sim_last_sound = -1;
void sound_play(sound_t s) { sim_last_sound = (int)s; }

/* touch: the simulator injects samples */
touch_raw_t sim_touch;
uint8_t sim_touch_pressed;
uint8_t touch_sample(touch_raw_t *r)
{
    *r = sim_touch;
    return sim_touch_pressed;
}

/* EEPROM in RAM, through the same record format */
static uint8_t eeprom[4096];
void sim_eeprom_erase(void) { memset(eeprom, 0xFF, sizeof(eeprom)); }
uint8_t nvm_load(uint16_t addr, uint16_t magic, uint8_t version, void *payload, uint8_t len)
{
    return store_unpack(eeprom + addr, magic, version, payload, len);
}
void nvm_save(uint16_t addr, uint16_t magic, uint8_t version, const void *payload, uint8_t len)
{
    store_pack(eeprom + addr, magic, version, payload, len);
}

/* UART log goes to stdout when verbose */
int sim_verbose;
void log_printf_P(const char *fmt, ...)
{
    if (!sim_verbose) return;
    va_list ap;
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
}
void uart_putc(uint8_t c) { (void)c; }
void uart_write(const uint8_t *p, uint16_t n) { (void)p; (void)n; }
void uart_puts(const char *s) { (void)s; }
void uart_puts_P(const char *s) { (void)s; }

/* Timer1 time base: 4 us per tick, follows the simulated clock */
#include "perf.h"
uint32_t perf_ticks(void) { return sim_now * 250; }

/* ADC: light sensor noise for the random seed */
#include "adc.h"
uint16_t sim_adc_value = 512;
uint16_t adc_read(uint8_t channel) { (void)channel; return sim_adc_value; }
void adc_init(void) {}
