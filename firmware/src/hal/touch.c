#include <avr/io.h>
#include <util/delay.h>
#include "board.h"
#include "adc.h"
#include "lcd.h"
#include "touch.h"

#define A_PF (1 << TOUCH_A_PF)
#define A_PC (1 << TOUCH_A_PC)
#define B_PF (1 << TOUCH_B_PF)
#define B_PC (1 << TOUCH_B_PC)

/* Drives one plate (PC end HIGH, PF end LOW) and reads the voltage picked up
 * by the other plate's PF end, which is left floating. */
static uint16_t axis(uint8_t drive_a)
{
    uint8_t dpf = drive_a ? A_PF : B_PF, dpc = drive_a ? A_PC : B_PC;
    uint8_t spf = drive_a ? B_PF : A_PF, spc = drive_a ? B_PC : A_PC;
    uint8_t ch  = drive_a ? TOUCH_B_PF : TOUCH_A_PF;

    PORTC = dpc;
    DDRC  = (uint8_t)~spc;
    PORTF &= (uint8_t)~(dpf | spf);
    DDRF   = (uint8_t)((DDRF | dpf) & ~spf);
    _delay_us(30);
    uint16_t v = adc_read(ch);
    lcd_bus_restore();
    return v;
}

/* Plate A grounded at both ends, plate B's PF end pulled up and its PC end
 * floating: an open panel reads ~1023, contact pulls it down. */
static uint16_t contact(void)
{
    PORTC = 0;
    DDRC  = (uint8_t)~B_PC;
    PORTF = (uint8_t)((PORTF & ~A_PF) | B_PF);
    DDRF  = (uint8_t)((DDRF | A_PF) & ~B_PF);
    _delay_us(30);
    uint16_t v = adc_read(TOUCH_B_PF);
    lcd_bus_restore();
    return v;
}

static uint16_t median3(uint16_t a, uint16_t b, uint16_t c)
{
    if (a > b) { uint16_t t = a; a = b; b = t; }
    if (b > c) b = c;
    return a > b ? a : b;
}

uint8_t touch_sample(touch_raw_t *r)
{
    r->z = contact();
    if (r->z >= TOUCH_Z_PRESSED) return 0;
    uint16_t a0 = axis(1), b0 = axis(0);
    uint16_t a1 = axis(1), b1 = axis(0);
    uint16_t a2 = axis(1), b2 = axis(0);
    uint16_t z2 = contact();
    if (z2 >= TOUCH_Z_PRESSED) return 0;          /* released during the sample */
    r->a = median3(a0, a1, a2);
    r->b = median3(b0, b1, b2);
    if (z2 < r->z) r->z = z2;
    return 1;
}
