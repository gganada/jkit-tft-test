#include <avr/io.h>
#include <avr/pgmspace.h>
#include <util/atomic.h>
#include "board.h"
#include "io.h"
#include "systick.h"
#include "tone.h"
#include "debounce.h"

/* ---------------- LEDs ---------------- */
static uint8_t led_state;

void led_set(uint8_t mask)
{
    led_state = mask;
    PORTA = LED_ACTIVE_LOW ? (uint8_t)~mask : mask;
}

uint8_t led_get(void) { return led_state; }

/* ---------------- switches ---------------- */
static debounce_t sw_db;
static uint8_t sw_presses;

uint8_t sw_raw(void)
{
    uint8_t pins = PINE, m = 0;
    uint8_t on = SW_ACTIVE_LOW ? 0 : 1;
    if (((pins >> SW1_PIN) & 1) == on) m |= SW1;
    if (((pins >> SW2_PIN) & 1) == on) m |= SW2;
    return m;
}

void sw_poll(void)
{
    sw_presses |= debounce_update(&sw_db, sw_raw(), millis(), 0);
}

uint8_t sw_state(void) { return sw_db.stable; }

uint8_t sw_take_presses(void)
{
    uint8_t p = sw_presses;
    sw_presses = 0;
    return p;
}

/* ---------------- buzzer ---------------- */
typedef struct {
    uint8_t  cs;                /* 0 = rest */
    uint8_t  ocr;
    uint16_t ms;
} bz_note_t;

static bz_note_t bz_notes[BUZZER_MAX_NOTES];
static volatile uint8_t  bz_count, bz_index;
static volatile uint16_t bz_left_ms;

static void bz_output(const bz_note_t *n)
{
    if (n->cs) {
        OCR0  = n->ocr;
        TCNT0 = 0;
        TCCR0 = (1 << WGM01) | (1 << COM00) | n->cs;    /* CTC, toggle OC0 */
    } else {
        TCCR0 = 0;                                      /* OC0 released, pin LOW */
        PORTB &= ~(1 << BUZZER_PIN);
    }
}

void buzzer_play_P(const note_t *seq, uint8_t count)
{
    if (count > BUZZER_MAX_NOTES) count = BUZZER_MAX_NOTES;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) { bz_count = 0; }
    for (uint8_t i = 0; i < count; i++) {
        tone_cfg_t c;
        uint16_t hz = pgm_read_word(&seq[i].hz);
        bz_notes[i].ms = pgm_read_word(&seq[i].ms);
        if (hz && tone_config(F_CPU, hz, &c)) { bz_notes[i].cs = c.cs; bz_notes[i].ocr = c.ocr; }
        else                                   { bz_notes[i].cs = 0;    bz_notes[i].ocr = 0; }
    }
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        if (count) {
            bz_index = 0;
            bz_left_ms = bz_notes[0].ms;
            bz_output(&bz_notes[0]);
            bz_count = count;
        } else {
            bz_output(&(bz_note_t){ 0, 0, 0 });
        }
    }
}

void buzzer_stop(void)
{
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        bz_count = 0;
        bz_output(&(bz_note_t){ 0, 0, 0 });
    }
}

uint8_t buzzer_busy(void) { return bz_count != 0; }

void buzzer_tick_isr(void)
{
    if (!bz_count) return;
    if (bz_left_ms > 1) { bz_left_ms--; return; }
    if (++bz_index >= bz_count) {
        bz_count = 0;
        bz_output(&(bz_note_t){ 0, 0, 0 });
    } else {
        bz_left_ms = bz_notes[bz_index].ms;
        bz_output(&bz_notes[bz_index]);
    }
}

/* ---------------- init ---------------- */
void io_init(void)
{
    DDRA = 0xFF;
    led_set(0);

    DDRB  |= (1 << BUZZER_PIN);
    PORTB &= ~(1 << BUZZER_PIN);
    TCCR0 = 0;

    DDRE &= ~((1 << SW1_PIN) | (1 << SW2_PIN));
    if (SW_ACTIVE_LOW) PORTE |=  ((1 << SW1_PIN) | (1 << SW2_PIN));   /* pull-ups */
    else               PORTE &= ~((1 << SW1_PIN) | (1 << SW2_PIN));

    debounce_init(&sw_db, sw_raw(), millis());
    sw_presses = 0;
}
