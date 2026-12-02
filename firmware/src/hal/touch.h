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

/* Raw readings of the last touch_sample() call, for the UART log */
typedef struct {
    uint16_t z, z2;     /* contact before and after the position readings */
    uint16_t a[3];      /* the three readings behind the median (0 if not pressed) */
    uint16_t b[3];
} touch_dbg_t;
const touch_dbg_t *touch_last_dbg(void);

/* Wiring check without touching the panel (boot log):
 *   a_hi: PC7 HIGH, read at PF2 (same plate)  -> high when the plate conducts
 *   a_lo: PC7 LOW, PF2 pulled up              -> low when the plate conducts
 *   b_hi / b_lo: the same for plate B (PC6 / PF3)
 *   z_idle: contact reading with the panel untouched (well above TOUCH_Z_PRESSED) */
typedef struct {
    uint16_t z_idle, a_hi, a_lo, b_hi, b_lo;
} touch_probe_t;
void touch_probe(touch_probe_t *p);

#endif
