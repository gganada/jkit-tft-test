/*
 * tone.h - Timer0 CTC settings that toggle OC0 at a given audio frequency
 *
 *   f_out = f_cpu / (2 * N * (OCR0 + 1)),  N = Timer0 prescaler
 *   ATmega128 Timer0 clock select: 1:/1 2:/8 3:/32 4:/64 5:/128 6:/256 7:/1024
 */
#ifndef TONE_H
#define TONE_H

#include <stdint.h>

typedef struct {
    uint8_t cs;     /* CS02..CS00 value, 1..7 */
    uint8_t ocr;    /* OCR0 */
} tone_cfg_t;

/* Picks the smallest prescaler that can reach hz (best resolution).
 * Returns 1 on success, 0 if hz is 0 or out of range. */
uint8_t tone_config(uint32_t f_cpu, uint16_t hz, tone_cfg_t *cfg);

/* Frequency actually produced by cfg (rounded to the nearest Hz). */
uint32_t tone_actual_hz(uint32_t f_cpu, const tone_cfg_t *cfg);

#endif
