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

static touch_dbg_t dbg;

uint8_t touch_sample(touch_raw_t *r)
{
    r->z = contact();
    dbg.z = r->z;
    if (r->z >= TOUCH_Z_PRESSED) return 0;
    for (uint8_t i = 0; i < 3; i++) {
        dbg.a[i] = axis(1);
        dbg.b[i] = axis(0);
    }
    uint16_t z2 = contact();
    dbg.z2 = z2;
    if (z2 >= TOUCH_Z_PRESSED) return 0;          /* released during the sample */
    r->a = median3(dbg.a[0], dbg.a[1], dbg.a[2]);
    r->b = median3(dbg.b[0], dbg.b[1], dbg.b[2]);
    if (z2 < r->z) r->z = z2;
    return 1;
}

const touch_dbg_t *touch_last_dbg(void) { return &dbg; }

/* Plate continuity, the other plate left open:
 *  pc_high: PC end HIGH; the PF end is first discharged (driven LOW), then
 *           released without pull-up: it reads high only if the plate conducts
 *  else:    PC end LOW, PF end pulled up: it reads low only if the plate conducts */
static uint16_t continuity(uint8_t plate_a, uint8_t pc_high)
{
    uint8_t pf = plate_a ? A_PF : B_PF, pc = plate_a ? A_PC : B_PC;
    uint8_t opf = plate_a ? B_PF : A_PF, opc = plate_a ? B_PC : A_PC;
    uint8_t ch = plate_a ? TOUCH_A_PF : TOUCH_B_PF;

    PORTC = pc_high ? pc : 0;
    DDRC  = (uint8_t)~opc;                          /* other data lines LOW, other plate's PC end open */
    DDRF &= (uint8_t)~opf;
    PORTF &= (uint8_t)~(pf | opf);
    if (pc_high) {
        DDRF |= pf;                                 /* discharge the PF end */
        _delay_us(10);
        DDRF &= (uint8_t)~pf;                       /* then let the plate pull it up */
    } else {
        DDRF &= (uint8_t)~pf;
        PORTF |= pf;                                /* pull-up */
    }
    _delay_us(50);
    uint16_t v = adc_read(ch);
    lcd_bus_restore();
    return v;
}

void touch_probe(touch_probe_t *p)
{
    p->z_idle = contact();
    p->a_hi = continuity(1, 1);
    p->a_lo = continuity(1, 0);
    p->b_hi = continuity(0, 1);
    p->b_lo = continuity(0, 0);
}
