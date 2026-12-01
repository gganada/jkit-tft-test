/*
 * debounce.h - switch debouncing on a bit mask of "pressed" inputs
 *
 * A change of the raw input is accepted once it has stayed unchanged for
 * DEBOUNCE_MS. Time comes from the caller, so the logic is testable on the PC.
 */
#ifndef DEBOUNCE_H
#define DEBOUNCE_H

#include <stdint.h>

#define DEBOUNCE_MS 20

typedef struct {
    uint8_t  stable;        /* debounced pressed mask */
    uint8_t  last_raw;
    uint32_t changed_at;
} debounce_t;

void debounce_init(debounce_t *d, uint8_t raw, uint32_t now);

/* Feeds one raw sample. Returns the bits that became pressed;
 * *released (if not NULL) receives the bits that became released. */
uint8_t debounce_update(debounce_t *d, uint8_t raw, uint32_t now, uint8_t *released);

#endif
