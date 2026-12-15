/* Wiring diagnostic: judging register reads, plates, bridged lines and whole passes. */
#include <string.h>
#include "test.h"
#include "wirecheck.h"

static const wire_expect_t expect = { WIRE_PWR_ON, 0x28 };

/* readings of a healthy kit (values measured on the kit) */
static void healthy(wire_sample_t *s)
{
    memset(s, 0, sizeof(*s));
    for (int k = 0; k < 2; k++) {
        s->id[k][0] = 0x00; s->id[k][1] = 0x93; s->id[k][2] = 0x41;
        s->pwr[k] = 0x9C;
        s->madctl[k] = 0x28;
    }
    s->wr_used = 1;
    s->wr_value = s->wr_read = 0x55;
    s->panel_free = 1;
    s->a_hi = 888; s->a_lo = 32; s->b_hi = 891; s->b_lo = 28;
    s->idle = 0xFF;
    for (int i = 0; i < 8; i++) s->low[i] = (uint8_t)~(1 << i);
}

/* what a controller that does not drive 'open' lines returns with precharge 'pre' */
static uint8_t through(uint8_t v, uint8_t open, uint8_t pre)
{
    return (uint8_t)((v & ~open) | (pre & open));
}

static void open_lines(wire_sample_t *s, uint8_t open)
{
    for (int k = 0; k < 2; k++) {
        uint8_t pre = k ? 0xFF : 0x00;
        for (int i = 0; i < WIRE_ID_LEN; i++) s->id[k][i] = through(s->id[k][i], open, pre);
        s->pwr[k] = through(s->pwr[k], open, pre);
        s->madctl[k] = through(s->madctl[k], open, pre);
    }
}

SUITE(wirecheck)
{
    uint8_t lines;
    const uint8_t id[3] = { 0x00, 0x93, 0x41 };

    /* ---- one read ---- */
    CHECK_EQ(wire_judge_read(id, id, 3, 0x00, &lines), WIRE_READ_OK);
    CHECK_EQ(lines, 0);
    const uint8_t d5[3] = { 0x20, 0xB3, 0x61 };            /* D5 open, pull-ups */
    CHECK_EQ(wire_judge_read(d5, id, 3, 0xFF, &lines), WIRE_READ_LINES);
    CHECK_EQ(lines, 0x20);
    const uint8_t two[3] = { 0x00, 0x93, 0x40 | 0x02 };   /* D0 and D1 wrong */
    CHECK_EQ(wire_judge_read(two, id, 3, 0x00, &lines), WIRE_READ_LINES);
    CHECK_EQ(lines, 0x03);
    const uint8_t none0[3] = { 0, 0, 0 }, none1[3] = { 0xFF, 0xFF, 0xFF };
    CHECK_EQ(wire_judge_read(none0, id, 3, 0x00, &lines), WIRE_READ_CONTROL);  /* no answer */
    CHECK_EQ(wire_judge_read(none1, id, 3, 0xFF, &lines), WIRE_READ_CONTROL);
    CHECK_EQ(lines, 0);
    const uint8_t garbled[3] = { 0x00, 0x6C, 0x41 };
    CHECK_EQ(wire_judge_read(garbled, id, 3, 0x00, &lines), WIRE_READ_CONTROL);
    /* MADCTL 0x28 with no answer and precharge LOW: only 2 bits wrong, but all precharge */
    uint8_t mad = 0x28, got = 0x00;
    CHECK_EQ(wire_judge_read(&got, &mad, 1, 0x00, &lines), WIRE_READ_CONTROL);
    got = 0x08;                                             /* D5 alone */
    CHECK_EQ(wire_judge_read(&got, &mad, 1, 0x00, &lines), WIRE_READ_LINES);
    CHECK_EQ(lines, 0x20);

    /* every data line is seen as 0 and as 1 among the expected values */
    uint8_t ones = 0x00 | 0x93 | 0x41 | WIRE_PWR_ON | 0x28, zeros = (uint8_t)~0x00;
    CHECK_EQ(ones, 0xFF);
    CHECK_EQ(zeros, 0xFF);

    /* write patterns: each one 2+ bits away from "no answer"; together they set and clear every bit */
    uint8_t set = 0, clr = 0;
    for (uint8_t i = 0; i < WIRE_PATTERNS; i++) {
        uint8_t p = wire_pattern(i), n = 0;
        for (uint8_t v = p; v; v &= (uint8_t)(v - 1)) n++;
        CHECK(n >= 2 && n <= 6);
        set |= p;
        clr |= (uint8_t)~p;
    }
    CHECK_EQ(set, 0xFF);
    CHECK_EQ(clr, 0xFF);

    /* ---- plates ---- */
    CHECK(wire_plate_ok(888, 32));
    CHECK(wire_plate_ok(735, 37));                          /* pressed at the border */
    CHECK(!wire_plate_ok(4, 32));                           /* PF end never pulled up */
    CHECK(!wire_plate_ok(888, 1015));                       /* PC end never pulls down */

    /* ---- bridged lines ---- */
    uint8_t low[8];
    for (int i = 0; i < 8; i++) low[i] = (uint8_t)~(1 << i);
    CHECK_EQ(wire_bridged(0xFF, low), 0);
    low[3] &= (uint8_t)~0x10;                               /* D3 and D4 bridged */
    low[4] &= (uint8_t)~0x08;
    CHECK_EQ(wire_bridged(0xFF, low), 0x18);
    for (int i = 0; i < 8; i++) low[i] = (uint8_t)(~(1 << i) & ~0x04);
    CHECK_EQ(wire_bridged(0xFB, low), 0x04);                /* D2 tied to GND */
    for (int i = 0; i < 8; i++) low[i] = (uint8_t)~(1 << i);
    low[6] |= 0x40;                                         /* D6 tied to the supply */
    CHECK_EQ(wire_bridged(0xFF, low), 0x40);

    /* ---- whole passes ---- */
    wire_sample_t s;
    wire_pass_t p;
    healthy(&s);
    wire_evaluate(&s, &expect, &p);
    CHECK(wire_pass_ok(&p));

    for (int line = 0; line < 8; line++) {                  /* each single open line is named */
        healthy(&s);
        open_lines(&s, (uint8_t)(1 << line));
        wire_evaluate(&s, &expect, &p);
        CHECK_EQ(p.lines, 1 << line);
        CHECK_EQ(p.control, 0);
        CHECK_EQ(p.reset, 0);
    }

    healthy(&s);                                            /* controller silent */
    open_lines(&s, 0xFF);
    wire_evaluate(&s, &expect, &p);
    CHECK_EQ(p.control, 1);
    CHECK_EQ(p.lines, 0);

    healthy(&s);                                            /* kit log: D5 open, the ID command garbled */
    s.id[0][0] = 0x0B; s.id[0][1] = 0x00; s.id[0][2] = 0x00;
    s.id[1][0] = 0x2B; s.id[1][1] = 0x20; s.id[1][2] = 0x20;
    s.pwr[1] = 0xBC;
    s.madctl[0] = 0x08;
    wire_evaluate(&s, &expect, &p);
    CHECK_EQ(p.lines, 0x20);
    CHECK_EQ(p.control, 0);                                 /* D5, not a control line */
    s.pwr[0] = 0x00;                                        /* a register no line explains */
    wire_evaluate(&s, &expect, &p);
    CHECK_EQ(p.control, 1);

    healthy(&s);                                            /* ID read failing alone stays a control fault */
    memset(s.id, 0x0B, sizeof s.id);
    wire_evaluate(&s, &expect, &p);
    CHECK_EQ(p.control, 1);
    CHECK_EQ(p.lines, 0);

    healthy(&s);                                            /* kit log: controller holds the bus at 41 */
    memset(s.id, 0x41, sizeof s.id);
    s.pwr[0] = s.pwr[1] = s.madctl[0] = s.madctl[1] = 0x41;
    s.idle = 0x41;
    for (int i = 0; i < 8; i++) s.low[i] = (uint8_t)(0x41 & ~(1 << i));
    wire_evaluate(&s, &expect, &p);
    CHECK_EQ(p.control, 1);
    CHECK_EQ(p.bridged, 0);                                 /* not reported as bridges */

    healthy(&s);                                            /* reset: sleep in, display off, MADCTL 0 */
    s.pwr[0] = s.pwr[1] = 0x08;
    s.madctl[0] = s.madctl[1] = 0x00;
    s.wr_read = 0x00;
    wire_evaluate(&s, &expect, &p);
    CHECK_EQ(p.reset, 1);
    CHECK_EQ(p.lines, 0);
    CHECK_EQ(p.control, 0);

    healthy(&s);                                            /* the write direction only */
    s.wr_value = 0x0C; s.wr_read = 0x08; s.wr_pullup = 1;
    wire_evaluate(&s, &expect, &p);
    CHECK_EQ(p.lines, 0x04);

    healthy(&s);                                            /* plate A open */
    s.a_hi = 3; s.a_lo = 1012;
    wire_evaluate(&s, &expect, &p);
    CHECK_EQ(p.plates, 1);
    s.panel_free = 0;                                       /* pressed: plates and levels not judged */
    s.idle = 0x00;
    wire_evaluate(&s, &expect, &p);
    CHECK(wire_pass_ok(&p));

    /* ---- counting ---- */
    wire_counts_t c;
    wire_clear(&c);
    CHECK(wire_counts_ok(&c));
    wire_pass_t f = { 0x21, 1, 0, 2, 0x18 };
    wire_count(&c, &f);
    wire_count(&c, &f);
    healthy(&s);
    wire_evaluate(&s, &expect, &p);
    wire_count(&c, &p);
    CHECK_EQ(c.passes, 3);
    CHECK_EQ(c.line[0], 2);
    CHECK_EQ(c.line[5], 2);
    CHECK_EQ(c.line[1], 0);
    CHECK_EQ(c.item[WIRE_CONTROL], 2);
    CHECK_EQ(c.item[WIRE_RESET], 0);
    CHECK_EQ(c.item[WIRE_PLATE_A], 0);
    CHECK_EQ(c.item[WIRE_PLATE_B], 2);
    CHECK_EQ(c.item[WIRE_BRIDGE], 2);
    CHECK_EQ(c.bridged, 0x18);
    CHECK(!wire_counts_ok(&c));
    c.line[0] = 0xFFFF;
    wire_count(&c, &f);
    CHECK_EQ(c.line[0], 0xFFFF);                            /* saturates */
}
