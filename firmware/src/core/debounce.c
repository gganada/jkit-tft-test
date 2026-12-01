#include <stddef.h>
#include "debounce.h"

void debounce_init(debounce_t *d, uint8_t raw, uint32_t now)
{
    d->stable = raw;
    d->last_raw = raw;
    d->changed_at = now;
}

uint8_t debounce_update(debounce_t *d, uint8_t raw, uint32_t now, uint8_t *released)
{
    uint8_t pressed = 0, rel = 0;

    if (raw != d->last_raw) {
        d->last_raw = raw;
        d->changed_at = now;
    } else if (raw != d->stable && (uint32_t)(now - d->changed_at) >= DEBOUNCE_MS) {
        pressed = raw & (uint8_t)~d->stable;
        rel = d->stable & (uint8_t)~raw;
        d->stable = raw;
    }
    if (released) *released = rel;
    return pressed;
}
