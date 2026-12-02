#include <avr/io.h>
#include "stackmon.h"

#define CANARY 0xC5

extern uint8_t __data_start;
extern uint8_t _end;
extern uint8_t __stack;

/* runs in .init1, before the stack pointer is set up and before .data/.bss
 * initialization; it only touches the RAM above .bss */
void stackmon_paint(void) __attribute__((naked, used, section(".init1")));
void stackmon_paint(void)
{
    __asm__ volatile(
        "    ldi r30, lo8(_end)    \n"
        "    ldi r31, hi8(_end)    \n"
        "    ldi r24, %0           \n"
        "    ldi r25, hi8(__stack) \n"
        "    rjmp 2f               \n"
        "1:  st Z+, r24            \n"
        "2:  cpi r30, lo8(__stack) \n"
        "    cpc r31, r25          \n"
        "    brlo 1b               \n"
        "    breq 1b               \n"
        :
        : "i"(CANARY));
}

uint16_t ram_static_bytes(void) { return (uint16_t)(&_end - &__data_start); }

uint16_t ram_free_region(void) { return (uint16_t)(&__stack - &_end + 1); }

uint16_t ram_never_used(void)
{
    const uint8_t *p = &_end;
    uint16_t n = 0;
    while (p <= &__stack && *p == CANARY) { p++; n++; }
    return n;
}
