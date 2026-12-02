/*
 * perf.h - execution time measurement on Timer1 (proposal: measure with Timer1)
 * Timer1 runs free at clk/64 = 250 kHz (4 us per tick); an overflow interrupt
 * extends it to 32 bits (wraps after ~4.8 hours).
 */
#ifndef PERF_H
#define PERF_H

#include <stdint.h>

#define PERF_US_PER_TICK 4

void     perf_init(void);
uint32_t perf_ticks(void);
static inline uint32_t perf_us_since(uint32_t start) { return (perf_ticks() - start) * PERF_US_PER_TICK; }

#endif
