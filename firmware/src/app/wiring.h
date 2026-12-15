/*
 * wiring.h - takes the wiring diagnostic's readings on the kit (core/wirecheck.h
 * judges them) and writes them to the UART log. Used at boot (one short check)
 * and by the wiring diagnostic screen (continuous check).
 */
#ifndef WIRING_H
#define WIRING_H

#include <stdint.h>
#include "wirecheck.h"

/* Checks whether the controller reads back WRDISBV (0x51 -> 0x52); the write
 * test is used only then. Returns 1 if it does. Call after lcd_init(). */
uint8_t wiring_init(void);
void    wiring_done(void);                      /* puts WRDISBV back to 0 */

void wiring_expect(wire_expect_t *e);
void wiring_sample(wire_sample_t *s);           /* one pass (about 2 ms) */

/* UART log: the raw readings of a pass, and a summary of the counts */
void wiring_log_pass(const char *tag, const wire_sample_t *s, const wire_pass_t *p);
void wiring_log_counts(const char *tag, const wire_counts_t *c, uint32_t ms);

/* boot: a few passes, one log line; returns 1 if nothing was wrong */
uint8_t wiring_boot_check(void);

#endif
