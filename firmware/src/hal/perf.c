#include <avr/io.h>
#include <avr/interrupt.h>
#include <util/atomic.h>
#include "perf.h"

static volatile uint16_t overflows;

void perf_init(void)
{
    TCCR1A = 0;
    TCCR1B = (1 << CS11) | (1 << CS10);         /* normal mode, clk/64 */
    TCNT1 = 0;
    TIFR = (1 << TOV1);
    TIMSK |= (1 << TOIE1);
}

ISR(TIMER1_OVF_vect)
{
    overflows++;
}

uint32_t perf_ticks(void)
{
    uint16_t hi, lo;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        hi = overflows;
        lo = TCNT1;
        if ((TIFR & (1 << TOV1)) && lo < 0x8000) hi++;   /* overflow pending, not yet counted */
    }
    return ((uint32_t)hi << 16) | lo;
}
