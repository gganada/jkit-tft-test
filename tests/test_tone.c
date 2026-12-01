#include "test.h"
#include "tone.h"

#define FCPU 16000000UL

SUITE(tone)
{
    tone_cfg_t c;

    CHECK_EQ(tone_config(FCPU, 0, &c), 0);
    CHECK_EQ(tone_config(FCPU, 20, &c), 0);           /* below 30.5 Hz: unreachable */

    /* every audible frequency the sounds use is reachable within 2 % */
    for (uint32_t hz = 31; hz <= 8000; hz++) {
        if (!tone_config(FCPU, (uint16_t)hz, &c)) { CHECK(0); break; }
        uint32_t got = tone_actual_hz(FCPU, &c);
        long diff = (long)got - (long)hz;
        if (diff < 0) diff = -diff;
        if (diff * 100 > (long)hz * 2) { CHECK(diff * 100 <= (long)hz * 2); break; }
    }

    /* smallest prescaler is chosen: 1 kHz -> /32 with OCR0 = 249 */
    CHECK_EQ(tone_config(FCPU, 1000, &c), 1);
    CHECK_EQ(c.cs, 3);
    CHECK_EQ(c.ocr, 249);
    CHECK_EQ(tone_actual_hz(FCPU, &c), 1000);

    /* lowest sound used (220 Hz) */
    CHECK_EQ(tone_config(FCPU, 220, &c), 1);
    CHECK_NEAR(tone_actual_hz(FCPU, &c), 220, 2);
}
