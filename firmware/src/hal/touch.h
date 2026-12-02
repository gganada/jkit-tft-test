/*
 * touch.h - 4-wire resistive panel sharing pins with the LCD bus
 *
 * Plate A: LCD_WR (PF2/ADC2) <-> LCD_D7 (PC7); plate B: LCD_RS (PF3/ADC3) <-> LCD_D6 (PC6).
 * A measurement temporarily reconfigures those pins and restores the LCD bus
 * afterwards; it must not run while an LCD transaction is open (LCD_CS stays
 * HIGH throughout, so the controller ignores the pin activity).
 */
#ifndef TOUCH_H
#define TOUCH_H

#include <stdint.h>

typedef struct {
    uint16_t a;     /* position along plate A (sensed on plate B) */
    uint16_t b;     /* position along plate B (sensed on plate A) */
    uint16_t z;     /* contact: ~1023 open, lower = firmer press */
} touch_raw_t;

#define TOUCH_Z_PRESSED 600         /* z below this = pen down */

/* One filtered sample (median of 3 per axis, contact re-checked afterwards).
 * Returns 1 if the panel is pressed; r->a/b are valid only then. */
uint8_t touch_sample(touch_raw_t *r);

#endif
