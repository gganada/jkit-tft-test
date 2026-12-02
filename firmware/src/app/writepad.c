#include "compat.h"
#include "lcd.h"
#include "theme.h"
#include "layout.h"
#include "systick.h"
#include "perf.h"
#include "preprocess.h"
#include "stats.h"
#include "writepad.h"

#define INK_HALF 1          /* 3 px pen on the screen */

static canvas_t pad;
static uint8_t work[PP_WORK_BYTES];

static void hint(void)
{
    gfx_text_P(PAD_FRAME.x + 8, PAD_FRAME.y + 5, &font_12, PSTR("여기에 한 글자씩 쓰기"), C_MUTED, C_BG);
}

void wp_draw(void)
{
    rect_t f = PAD_FRAME, in = PAD_INNER;
    lcd_fill_rect(f.x, f.y, f.w, f.h, C_BG);
    gfx_dashed_rect(f.x, f.y, f.w, f.h, 6, 4, C_BORDER);
    canvas_init(&pad, in.x, in.y, in.w, in.h);
    hint();
}

void wp_clear(void)
{
    rect_t in = PAD_INNER;
    lcd_fill_rect(in.x, in.y, in.w, in.h, C_BG);
    canvas_clear(&pad);
    hint();
}

uint8_t wp_pen(const touch_evt_t *e)
{
    seg_t s;
    if (canvas_handle(&pad, e, millis(), &s)) {
        gfx_thick_line(s.x0, s.y0, s.x1, s.y1, INK_HALF, C_INK);
        return 1;
    }
    return 0;
}

uint8_t wp_due(uint32_t now) { return canvas_due(&pad, now); }
uint8_t wp_busy(void) { return pad.pen; }
uint8_t wp_has_ink(void) { return !canvas_empty(&pad); }
const stroke_buf_t *wp_strokes(void) { return &pad.strokes; }
uint8_t *wp_work(void) { return work; }

recog_status_t wp_recognize(uint16_t mask, recog_result_t *r, const uint8_t **img)
{
    uint32_t t0 = perf_ticks();
    const uint8_t *in = preprocess(&pad.strokes, work);
    uint32_t t1 = perf_ticks();
    if (in) {
        recog_image(in, mask, r);
        uint32_t t2 = perf_ticks();
        stats_record((t1 - t0) * PERF_US_PER_TICK, (t2 - t1) * PERF_US_PER_TICK);
    } else {
        r->status = RECOG_NONE;
        r->cls = 0xFF;
        r->prob_pct = 0;
    }
    if (img) *img = in;
    wp_clear();
    return r->status;
}
