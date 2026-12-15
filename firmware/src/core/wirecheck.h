/*
 * wirecheck.h - wiring diagnostic of the LCD shield: judging the readings
 * (hardware independent; app/wiring.c takes the readings on the kit)
 *
 * LCD bus: controller registers with known contents are read back, each one
 * twice: with the data lines precharged LOW and left floating, and with the
 * pull-ups on. A line that does not reach the controller then reads the
 * precharge level instead of the controller's bit, and among the expected
 * values every line is once 0 and once 1:
 *     RDDID (0xD3) 00 93 41, RDDPM (0x0A) 9C, RDDMADCTL (0x0B) 28
 * When the controller supports it, a pattern written to WRDISBV (0x51) is
 * read back from RDDISBV (0x52) as well, which checks the write direction too.
 *
 * A wrong read is judged as
 *   - 1 or 2 bits wrong: those data lines
 *   - every byte equal to the precharge with 2+ bits wrong (no answer from
 *     the controller), or 3+ bits wrong (garbled transfer): the control lines
 *     (RD, WR, RS, CS) or the supply rather than one data line
 *   - the ID reads correctly in both modes but the controller is in sleep or
 *     display off: it was reset (LCD_RST or the supply)
 *
 * Touch plates (they share pins with the bus): continuity from end to end.
 * Bridged lines: with the controller deselected, each data line in turn is
 * driven LOW while the others are held by the pull-ups; a line that follows
 * it, or reads LOW on its own, is bridged. Both are judged only while the
 * panel is not pressed (pressed plates connect D6 and D7 through the film).
 */
#ifndef WIRECHECK_H
#define WIRECHECK_H

#include <stdint.h>

#define WIRE_ID_LEN       3
#define WIRE_PWR_ON       0x9C      /* RDDPM after the init: booster, sleep out, normal, display on */
#define WIRE_PWR_UP_BITS  0x14      /* sleep out + display on */
#define WIRE_PLATE_HI_MIN 600       /* plate end HIGH, read at the other end (kit: 860..891) */
#define WIRE_PLATE_LO_MAX 200       /* plate end LOW, other end pulled up (kit: 26..38) */
#define WIRE_PATTERNS     18        /* write/read test patterns */

typedef struct {
    uint8_t pwr;                    /* RDDPM expected (WIRE_PWR_ON) */
    uint8_t madctl;                 /* MADCTL written by the init */
} wire_expect_t;

/* one pass of readings; [0] = data lines precharged LOW, [1] = pull-ups */
typedef struct {
    uint8_t  id[2][WIRE_ID_LEN];
    uint8_t  pwr[2];
    uint8_t  madctl[2];
    uint8_t  wr_used;               /* write/read test done in this pass */
    uint8_t  wr_pullup;
    uint8_t  wr_value, wr_read;
    uint8_t  panel_free;            /* panel not pressed: plates and levels measured */
    uint16_t a_hi, a_lo, b_hi, b_lo;
    uint8_t  idle;                  /* data line levels with nothing driven */
    uint8_t  low[8];                /* levels with line i driven LOW */
} wire_sample_t;

/* what one pass found */
typedef struct {
    uint8_t lines;                  /* data lines that read wrong */
    uint8_t control;                /* a read had no answer or a garbled one */
    uint8_t reset;                  /* the controller was reset */
    uint8_t plates;                 /* bit 0 plate A, bit 1 plate B not conducting */
    uint8_t bridged;                /* bridged data lines */
} wire_pass_t;

enum { WIRE_CONTROL, WIRE_RESET, WIRE_PLATE_A, WIRE_PLATE_B, WIRE_BRIDGE, WIRE_ITEMS };

typedef struct {
    uint32_t passes;
    uint16_t line[8];               /* passes in which data line i read wrong (saturating) */
    uint16_t item[WIRE_ITEMS];      /* passes with each of the other faults */
    uint8_t  bridged;               /* every line found bridged so far */
} wire_counts_t;

typedef enum { WIRE_READ_OK, WIRE_READ_LINES, WIRE_READ_CONTROL } wire_read_t;

/* got/expect: n bytes; pre: 0x00 or 0xFF (precharge). Sets *lines for WIRE_READ_LINES. */
wire_read_t wire_judge_read(const uint8_t *got, const uint8_t *expect, uint8_t n, uint8_t pre, uint8_t *lines);
uint8_t wire_plate_ok(uint16_t hi, uint16_t lo);
uint8_t wire_bridged(uint8_t idle, const uint8_t low[8]);
uint8_t wire_pattern(uint8_t i);    /* i < WIRE_PATTERNS; each differs from 00 and FF in 2+ bits */

void    wire_evaluate(const wire_sample_t *s, const wire_expect_t *e, wire_pass_t *p);
uint8_t wire_pass_ok(const wire_pass_t *p);
uint8_t wire_counts_ok(const wire_counts_t *c);
void    wire_clear(wire_counts_t *c);
void    wire_count(wire_counts_t *c, const wire_pass_t *p);

#endif
