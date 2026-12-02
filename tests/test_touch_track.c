#include "test.h"
#include "touch_track.h"

static touch_track_t t;
static touch_evt_t e;

static int feed(uint8_t pressed, int16_t x, int16_t y)
{
    e.type = TOUCH_NONE;
    return touch_track_update(&t, pressed, x, y, &e);
}

SUITE(touch_track)
{
    touch_track_init(&t);

    /* a single pressed sample is not a touch */
    CHECK_EQ(feed(1, 50, 50), 0);
    CHECK_EQ(feed(0, 0, 0), 0);
    CHECK_EQ(feed(0, 0, 0), 0);

    /* pen down after two pressed samples */
    CHECK_EQ(feed(1, 50, 50), 0);
    CHECK_EQ(feed(1, 51, 50), 1);
    CHECK_EQ(e.type, TOUCH_DOWN);
    CHECK_EQ(e.x, 51);

    /* moves */
    CHECK_EQ(feed(1, 55, 52), 1);
    CHECK_EQ(e.type, TOUCH_MOVE);
    CHECK_EQ(e.y, 52);
    CHECK_EQ(feed(1, 55, 52), 0);              /* no change, no event */

    /* a short bounce (two released samples) does not end the stroke */
    CHECK_EQ(feed(0, 0, 0), 0);
    CHECK_EQ(feed(0, 0, 0), 0);
    CHECK_EQ(feed(1, 57, 53), 1);
    CHECK_EQ(e.type, TOUCH_MOVE);

    /* one wild sample is dropped, the pen stays where it was */
    CHECK_EQ(feed(1, 200, 53), 0);
    CHECK_EQ(feed(1, 58, 54), 1);
    CHECK_EQ(e.x, 58);

    /* a real fast move (two samples far away) is accepted on the second one */
    CHECK_EQ(feed(1, 120, 54), 0);
    CHECK_EQ(feed(1, 121, 54), 1);
    CHECK_EQ(e.x, 121);

    /* pen up after three released samples, at the last position */
    CHECK_EQ(feed(0, 0, 0), 0);
    CHECK_EQ(feed(0, 0, 0), 0);
    CHECK_EQ(feed(0, 0, 0), 1);
    CHECK_EQ(e.type, TOUCH_UP);
    CHECK_EQ(e.x, 121);
    CHECK_EQ(feed(0, 0, 0), 0);
}
