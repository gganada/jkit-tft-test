#include "test.h"
#include "debounce.h"

SUITE(debounce)
{
    debounce_t d;
    uint8_t rel;

    debounce_init(&d, 0, 0);
    CHECK_EQ(d.stable, 0);

    /* bouncing press: accepted only after DEBOUNCE_MS without change */
    CHECK_EQ(debounce_update(&d, 1, 1, &rel), 0);
    CHECK_EQ(debounce_update(&d, 0, 3, &rel), 0);
    CHECK_EQ(debounce_update(&d, 1, 5, &rel), 0);
    CHECK_EQ(debounce_update(&d, 1, 5 + DEBOUNCE_MS - 1, &rel), 0);
    CHECK_EQ(debounce_update(&d, 1, 5 + DEBOUNCE_MS, &rel), 1);
    CHECK_EQ(rel, 0);
    CHECK_EQ(d.stable, 1);

    /* holding produces no further presses */
    CHECK_EQ(debounce_update(&d, 1, 200, &rel), 0);

    /* second switch pressed while the first is held */
    CHECK_EQ(debounce_update(&d, 3, 300, &rel), 0);
    CHECK_EQ(debounce_update(&d, 3, 300 + DEBOUNCE_MS, &rel), 2);

    /* release of both */
    CHECK_EQ(debounce_update(&d, 0, 400, &rel), 0);
    CHECK_EQ(debounce_update(&d, 0, 400 + DEBOUNCE_MS, &rel), 0);
    CHECK_EQ(rel, 3);
    CHECK_EQ(d.stable, 0);

    /* a glitch shorter than the debounce time is ignored */
    CHECK_EQ(debounce_update(&d, 2, 500, &rel), 0);
    CHECK_EQ(debounce_update(&d, 0, 505, &rel), 0);
    CHECK_EQ(debounce_update(&d, 0, 600, &rel), 0);
    CHECK_EQ(d.stable, 0);

    /* millis() wrap-around */
    debounce_init(&d, 0, 0xFFFFFFF0UL);
    CHECK_EQ(debounce_update(&d, 1, 0xFFFFFFF8UL, &rel), 0);
    CHECK_EQ(debounce_update(&d, 1, 0xFFFFFFF8UL + DEBOUNCE_MS, &rel), 1);
}
