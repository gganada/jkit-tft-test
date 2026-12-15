#include <string.h>
#include "compat.h"
#include "wirecheck.h"

static const uint8_t id_expect[WIRE_ID_LEN] = { 0x00, 0x93, 0x41 };

/* walking pairs of 1s and of 0s, then alternating bits */
static const uint8_t patterns[WIRE_PATTERNS] PROGMEM = {
    0x03, 0x06, 0x0C, 0x18, 0x30, 0x60, 0xC0, 0x81,
    0xFC, 0xF9, 0xF3, 0xE7, 0xCF, 0x9F, 0x3F, 0x7E,
    0x55, 0xAA,
};

uint8_t wire_pattern(uint8_t i) { return pgm_read_byte(&patterns[i % WIRE_PATTERNS]); }

static uint8_t bit_count(uint8_t v)
{
    uint8_t n = 0;
    for (; v; v &= (uint8_t)(v - 1)) n++;
    return n;
}

wire_read_t wire_judge_read(const uint8_t *got, const uint8_t *expect, uint8_t n, uint8_t pre, uint8_t *lines)
{
    uint8_t diff = 0, all_pre = 1;
    for (uint8_t i = 0; i < n; i++) {
        diff |= (uint8_t)(got[i] ^ expect[i]);
        if (got[i] != pre) all_pre = 0;
    }
    *lines = 0;
    if (!diff) return WIRE_READ_OK;
    uint8_t bits = bit_count(diff);
    if ((all_pre && bits >= 2) || bits > 2) return WIRE_READ_CONTROL;
    *lines = diff;
    return WIRE_READ_LINES;
}

uint8_t wire_plate_ok(uint16_t hi, uint16_t lo)
{
    return hi >= WIRE_PLATE_HI_MIN && lo <= WIRE_PLATE_LO_MAX;
}

uint8_t wire_bridged(uint8_t idle, const uint8_t low[8])
{
    uint8_t bad = (uint8_t)~idle;                       /* LOW with nothing driven: tied to GND */
    for (uint8_t i = 0; i < 8; i++) {
        uint8_t bit = (uint8_t)(1 << i);
        if (low[i] & bit) bad |= bit;                   /* would not go LOW: tied to the supply */
        uint8_t follow = (uint8_t)(~low[i] & idle & ~bit);  /* went LOW together with it */
        if (follow) bad |= (uint8_t)(follow | bit);
    }
    return bad;
}

/* judges one read and adds the verdict to the pass */
static wire_read_t judge(wire_pass_t *p, const uint8_t *got, const uint8_t *expect, uint8_t n, uint8_t pre)
{
    uint8_t lines;
    wire_read_t r = wire_judge_read(got, expect, n, pre, &lines);
    if (r == WIRE_READ_LINES)   p->lines |= lines;
    if (r == WIRE_READ_CONTROL) p->control = 1;
    return r;
}

void wire_evaluate(const wire_sample_t *s, const wire_expect_t *e, wire_pass_t *p)
{
    uint8_t id_ok = 1;
    wire_pass_t idp;
    memset(p, 0, sizeof(*p));
    memset(&idp, 0, sizeof(idp));

    for (uint8_t k = 0; k < 2; k++)
        if (judge(&idp, s->id[k], id_expect, WIRE_ID_LEN, k ? 0xFF : 0x00) != WIRE_READ_OK) id_ok = 0;

    /* the bus works but the controller lost its setup: it was reset; its other
       registers are back to their defaults and say nothing about the lines */
    if (id_ok && s->pwr[0] == s->pwr[1] && (s->pwr[0] & WIRE_PWR_UP_BITS) != WIRE_PWR_UP_BITS) {
        p->reset = 1;
    } else {
        for (uint8_t k = 0; k < 2; k++) {
            uint8_t pre = k ? 0xFF : 0x00;
            judge(p, &s->pwr[k], &e->pwr, 1, pre);
            judge(p, &s->madctl[k], &e->madctl, 1, pre);
        }
        if (s->wr_used)
            judge(p, &s->wr_read, &s->wr_value, 1, s->wr_pullup ? 0xFF : 0x00);
    }

    /* a cut data line also garbles the command bytes, so the three-byte ID read
       then fails in many bits (seen on the kit with D5 open: id 0B 00 00 / 2B 20 20).
       When the one-byte registers name the lines and nothing else, the ID failure
       is theirs, not a control line's. */
    p->lines |= idp.lines;
    if (idp.control && !(p->lines && !p->control)) p->control = 1;

    if (s->panel_free) {
        if (!wire_plate_ok(s->a_hi, s->a_lo)) p->plates |= 1;
        if (!wire_plate_ok(s->b_hi, s->b_lo)) p->plates |= 2;
        /* a controller that lost its control lines can keep driving the bus with
           CS HIGH (seen on the kit: every read and the idle levels all 41), which
           looks like bridges; that pass is already a control fault */
        if (!p->control) p->bridged = wire_bridged(s->idle, s->low);
    }
}

uint8_t wire_pass_ok(const wire_pass_t *p)
{
    return !(p->lines | p->control | p->reset | p->plates | p->bridged);
}

uint8_t wire_counts_ok(const wire_counts_t *c)
{
    for (uint8_t i = 0; i < 8; i++)
        if (c->line[i]) return 0;
    for (uint8_t i = 0; i < WIRE_ITEMS; i++)
        if (c->item[i]) return 0;
    return 1;
}

void wire_clear(wire_counts_t *c) { memset(c, 0, sizeof(*c)); }

static void inc(uint16_t *v)
{
    if (*v != 0xFFFF) (*v)++;
}

void wire_count(wire_counts_t *c, const wire_pass_t *p)
{
    c->passes++;
    for (uint8_t i = 0; i < 8; i++)
        if (p->lines & (1 << i)) inc(&c->line[i]);
    if (p->control) inc(&c->item[WIRE_CONTROL]);
    if (p->reset) inc(&c->item[WIRE_RESET]);
    if (p->plates & 1) inc(&c->item[WIRE_PLATE_A]);
    if (p->plates & 2) inc(&c->item[WIRE_PLATE_B]);
    if (p->bridged) inc(&c->item[WIRE_BRIDGE]);
    c->bridged |= p->bridged;
}
