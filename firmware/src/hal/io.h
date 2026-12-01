/*
 * io.h - on-board LEDs (PORTA), switches SW1/SW2 (PE4/PE5) and the passive
 * buzzer on PB4, driven by Timer0 in CTC toggle mode (no CPU time per cycle).
 */
#ifndef IO_H
#define IO_H

#include <stdint.h>

/* ---- LEDs: bit i of the mask = LED (i+1) ---- */
void    led_set(uint8_t mask);
uint8_t led_get(void);

/* ---- switches ---- */
#define SW1 0x01
#define SW2 0x02

uint8_t sw_raw(void);           /* undebounced pressed mask (boot-time combos) */
void    sw_poll(void);          /* call from the main loop */
uint8_t sw_state(void);         /* debounced pressed mask */
uint8_t sw_take_presses(void);  /* presses since the last call, then cleared */

/* ---- buzzer ---- */
typedef struct {
    uint16_t hz;                /* 0 = rest */
    uint16_t ms;
} note_t;

#define BUZZER_MAX_NOTES 8

/* Plays a note sequence stored in program memory; replaces any current sound. */
void    buzzer_play_P(const note_t *seq, uint8_t count);
void    buzzer_stop(void);
uint8_t buzzer_busy(void);
void    buzzer_tick_isr(void);  /* called by the 1 ms tick interrupt */

void io_init(void);

#endif
