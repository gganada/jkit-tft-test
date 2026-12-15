#include <string.h>
#include "compat.h"
#include "lcd.h"
#include "touch.h"
#include "uart.h"
#include "wiring.h"

#define RDDID     0xD3
#define RDDPM     0x0A
#define RDDMADCTL 0x0B
#define WRDISBV   0x51
#define RDDISBV   0x52

#define BOOT_PASSES 16

static uint8_t write_test, pattern, pattern_pullup;

uint8_t wiring_init(void)
{
    static const uint8_t probe[2] = { 0xA5, 0x5A };
    uint8_t ok = 1, v;
    for (uint8_t i = 0; i < 2; i++) {
        lcd_write_reg(WRDISBV, probe[i]);
        for (uint8_t pu = 0; pu < 2; pu++) {
            lcd_read_reg(RDDISBV, pu, &v, 1);
            if (v != probe[i]) ok = 0;
        }
    }
    lcd_write_reg(WRDISBV, 0);
    write_test = ok;
    pattern = pattern_pullup = 0;
    return ok;
}

void wiring_done(void) { lcd_write_reg(WRDISBV, 0); }

void wiring_expect(wire_expect_t *e)
{
    e->pwr = WIRE_PWR_ON;
    e->madctl = lcd_madctl();
}

void wiring_sample(wire_sample_t *s)
{
    memset(s, 0, sizeof(*s));
    for (uint8_t k = 0; k < 2; k++) {
        lcd_read_reg(RDDID, k, s->id[k], WIRE_ID_LEN);
        lcd_read_reg(RDDPM, k, &s->pwr[k], 1);
        lcd_read_reg(RDDMADCTL, k, &s->madctl[k], 1);
    }
    if (write_test) {
        s->wr_used = 1;
        s->wr_pullup = pattern_pullup;
        s->wr_value = wire_pattern(pattern);
        lcd_write_reg(WRDISBV, s->wr_value);
        lcd_read_reg(RDDISBV, pattern_pullup, &s->wr_read, 1);
        if (++pattern == WIRE_PATTERNS) {           /* every pattern with both precharges */
            pattern = 0;
            pattern_pullup ^= 1;
        }
    }
    touch_probe_t t;
    touch_probe(&t);
    s->panel_free = t.z_idle >= TOUCH_Z_PRESSED;
    s->a_hi = t.a_hi; s->a_lo = t.a_lo;
    s->b_hi = t.b_hi; s->b_lo = t.b_lo;
    if (s->panel_free) lcd_bus_levels(&s->idle, s->low);
}

void wiring_log_pass(const char *tag, const wire_sample_t *s, const wire_pass_t *p)
{
    LOG("wire %s: lines %02X control %u reset %u plates %u bridged %02X"
        " | id %02X %02X %02X / %02X %02X %02X | pwr %02X %02X | madctl %02X %02X",
        tag, p->lines, p->control, p->reset, p->plates, p->bridged,
        s->id[0][0], s->id[0][1], s->id[0][2], s->id[1][0], s->id[1][1], s->id[1][2],
        s->pwr[0], s->pwr[1], s->madctl[0], s->madctl[1]);
    if (s->wr_used) LOG(" | write %02X read %02X pre %02X", s->wr_value, s->wr_read, s->wr_pullup ? 0xFF : 0x00);
    if (s->panel_free)
        LOG(" | plate A %u %u B %u %u | levels %02X\n", s->a_hi, s->a_lo, s->b_hi, s->b_lo, s->idle);
    else
        LOG(" | panel pressed\n");
}

void wiring_log_counts(const char *tag, const wire_counts_t *c, uint32_t ms)
{
    LOG("wire %s: %lu passes in %lu s, write test %u | D0-D7 errors",
        tag, (unsigned long)c->passes, (unsigned long)(ms / 1000), write_test);
    for (uint8_t i = 0; i < 8; i++) LOG(" %u", c->line[i]);
    LOG(" | control %u reset %u plate A %u B %u bridged %u (lines %02X)",
        c->item[WIRE_CONTROL], c->item[WIRE_RESET], c->item[WIRE_PLATE_A], c->item[WIRE_PLATE_B],
        c->item[WIRE_BRIDGE], c->bridged);
    if (wire_counts_ok(c)) LOG(" | ok\n");
    else                   LOG(" | FAULT\n");
}

uint8_t wiring_boot_check(void)
{
    wire_expect_t e;
    wire_sample_t s;
    wire_pass_t p;
    wire_counts_t c;
    uint8_t logged = 0;

    wiring_init();
    wiring_expect(&e);
    wire_clear(&c);
    for (uint8_t i = 0; i < BOOT_PASSES; i++) {
        wiring_sample(&s);
        wire_evaluate(&s, &e, &p);
        wire_count(&c, &p);
        if (!wire_pass_ok(&p) && !logged) {         /* the first bad pass in full */
            wiring_log_pass("boot", &s, &p);
            logged = 1;
        }
    }
    wiring_done();
    wiring_log_counts("boot", &c, 0);
    return wire_counts_ok(&c);
}
