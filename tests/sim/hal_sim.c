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
static touch_dbg_t sim_dbg;
uint8_t touch_sample(touch_raw_t *r)
{
    *r = sim_touch;
    sim_dbg = (touch_dbg_t){ sim_touch.z, sim_touch.z, { sim_touch.a, sim_touch.a, sim_touch.a },
                             { sim_touch.b, sim_touch.b, sim_touch.b } };
    return sim_touch_pressed;
}
const touch_dbg_t *touch_last_dbg(void) { return &sim_dbg; }
touch_probe_t sim_probe = { 1000, 880, 30, 880, 30 };      /* z_idle, plate A hi/lo, plate B hi/lo */
void touch_probe(touch_probe_t *p) { *p = sim_probe; }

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

/* UART log: kept in sim_log (the tests read it), also on stdout when verbose */
int sim_verbose;
char sim_log[16384];
int sim_log_len;
void log_printf_P(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    if (sim_log_len < (int)sizeof(sim_log) - 1) {
        int n = vsnprintf(sim_log + sim_log_len, sizeof(sim_log) - (size_t)sim_log_len, fmt, ap);
        if (n > 0) sim_log_len += n;
        if (sim_log_len > (int)sizeof(sim_log) - 1) sim_log_len = (int)sizeof(sim_log) - 1;
    }
    va_end(ap);
    if (!sim_verbose) return;
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
}
/* UART: transmitted bytes are captured, received bytes are injected */
uint8_t sim_uart_tx[16384];
int sim_uart_tx_len;
static void (*sim_rx_hook)(uint8_t);

void uart_putc(uint8_t c)
{
    if (sim_uart_tx_len < (int)sizeof(sim_uart_tx)) sim_uart_tx[sim_uart_tx_len++] = c;
}
void uart_write(const uint8_t *p, uint16_t n) { while (n--) uart_putc(*p++); }
void uart_puts(const char *s) { while (*s) uart_putc((uint8_t)*s++); }
void uart_puts_P(const char *s) { uart_puts(s); }
void uart_set_rx_hook(void (*hook)(uint8_t c)) { sim_rx_hook = hook; }
int sim_uart_rx_hooked(void) { return sim_rx_hook != 0; }
void sim_uart_rx(const uint8_t *p, int n)
{
    for (int i = 0; i < n; i++)
        if (sim_rx_hook) sim_rx_hook(p[i]);
}

/* Timer1 time base: 4 us per tick, follows the simulated clock */
#include "perf.h"
uint32_t perf_ticks(void) { return sim_now * 250; }

/* ADC: light sensor noise for the random seed */
#include "adc.h"
uint16_t sim_adc_value = 512;
uint16_t adc_read(uint8_t channel) { (void)channel; return sim_adc_value; }
void adc_init(void) {}

/* SRAM monitor: fixed values on the PC */
#include "stackmon.h"
uint16_t ram_static_bytes(void) { return 2500; }
uint16_t ram_free_region(void) { return 1596; }
uint16_t ram_never_used(void) { return 1100; }
