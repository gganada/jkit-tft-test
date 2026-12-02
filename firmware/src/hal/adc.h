/* adc.h - 10-bit ADC, AVCC reference, 125 kHz conversion clock */
#ifndef ADC_H
#define ADC_H

#include <stdint.h>

void     adc_init(void);
uint16_t adc_read(uint8_t channel);     /* second of two conversions (input settled) */

#endif
