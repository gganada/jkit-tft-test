#include <avr/io.h>
#include <avr/interrupt.h>
#include <util/atomic.h>
#include "systick.h"
#include "io.h"

static volatile uint32_t ms_count;

void systick_init(void)
{
    TCCR2 = (1 << WGM21) | (1 << CS21) | (1 << CS20);   /* CTC, clk/64 = 250 kHz */
    OCR2  = 249;                                         /* 250 counts = 1 ms */
    TCNT2 = 0;
    TIFR  = (1 << OCF2);
    TIMSK |= (1 << OCIE2);
}

ISR(TIMER2_COMP_vect)
{
    ms_count++;
    buzzer_tick_isr();
}

uint32_t millis(void)
{
    uint32_t v;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) { v = ms_count; }
    return v;
}

void delay_ms(uint16_t ms)
{
    uint32_t start = millis();
    while ((uint32_t)(millis() - start) < ms)
        ;
}
