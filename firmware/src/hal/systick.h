/* systick.h - 1 ms system tick on Timer2 (CTC, clk/64, OCR2 = 249) */
#ifndef SYSTICK_H
#define SYSTICK_H

#include <stdint.h>

void     systick_init(void);
uint32_t millis(void);
void     delay_ms(uint16_t ms);     /* busy wait on the tick (interrupts must be on) */

#endif
