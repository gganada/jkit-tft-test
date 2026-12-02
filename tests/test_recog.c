#include <math.h>
#include <string.h>
#include "test.h"
#include "recog.h"
#include "preprocess.h"

static stroke_buf_t s;
static uint8_t work[PP_WORK_BYTES];

static void poly(const int16_t *xy, int n)
{
    for (int i = 0; i < n; i++) stroke_add(&s, xy[2 * i], xy[2 * i + 1]);
    stroke_pen_up(&s);
}

static void arc(double cx, double cy, double rx, double ry, double a0, double a1, int steps)
{
    for (int i = 0; i <= steps; i++) {
        double a = a0 + (a1 - a0) * i / steps;
        stroke_add(&s, (int16_t)lround(cx + rx * cos(a)), (int16_t)lround(cy + ry * sin(a)));
    }
    stroke_pen_up(&s);
}

static int recognize(uint16_t mask, recog_result_t *r)
{
    recog_strokes(&s, work, mask, r);
    return r->status == RECOG_OK ? r->cls : -1;
}

SUITE(recog)
{
    recog_result_t r;

    /* decisions from logits */
    int8_t lg[MODEL_CLASSES];
    memset(lg, -100, sizeof(lg));
    lg[7] = 100;
    CHECK_EQ(recog_decide(lg, MASK_DIGITS, &r), RECOG_OK);
    CHECK_EQ(r.cls, 7);
    CHECK(r.prob_pct >= 99);
    /* two equally likely classes: 50 %, below the threshold -> ask again */
    lg[3] = 100;
    CHECK_EQ(recog_decide(lg, MASK_DIGITS, &r), RECOG_UNSURE);
    CHECK_EQ(r.prob_pct, 50);
    /* the context mask removes a stronger class that is not allowed here */
    memset(lg, -100, sizeof(lg));
    lg[CLS_TIMES] = 120;
    lg[4] = 90;
    CHECK_EQ(recog_decide(lg, MASK_DIGITS, &r), RECOG_OK);
    CHECK_EQ(r.cls, 4);
    CHECK_EQ(recog_decide(lg, MASK_ALL, &r), RECOG_OK);
    CHECK_EQ(r.cls, CLS_TIMES);
    CHECK_EQ(recog_decide(lg, 0, &r), RECOG_NONE);

    /* texts and evaluation characters */
    CHECK(strcmp(recog_text_P(CLS_DIVIDE), "\xC3\xB7") == 0);
    CHECK(strcmp(recog_text_P(5), "5") == 0);
    CHECK_EQ(recog_ascii(CLS_MINUS), '-');
    CHECK_EQ(recog_ascii(CLS_TIMES), '*');
    CHECK_EQ(recog_ascii(9), '9');

    /* nothing written / a tap */
    stroke_clear(&s);
    CHECK_EQ(recog_strokes(&s, work, MASK_ALL, &r), RECOG_NONE);
    stroke_add(&s, 100, 50); stroke_pen_up(&s);
    CHECK_EQ(recog_strokes(&s, work, MASK_ALL, &r), RECOG_NONE);

    /* end to end: strokes as written on the kit's canvas -> the firmware pipeline */
    stroke_clear(&s);
    poly((const int16_t[]){ 150, 12, 151, 60, 150, 104 }, 3);                       /* 1 */
    CHECK_EQ(recognize(MASK_DIGITS, &r), 1);

    stroke_clear(&s);
    poly((const int16_t[]){ 110, 18, 175, 16, 160, 45, 140, 80, 128, 105 }, 5);     /* 7 */
    CHECK_EQ(recognize(MASK_DIGITS, &r), 7);

    stroke_clear(&s);
    arc(150, 60, 30, 44, -M_PI / 2, 1.5 * M_PI + 0.2, 48);                            /* 0 */
    CHECK_EQ(recognize(MASK_DIGITS, &r), 0);

    stroke_clear(&s);
    poly((const int16_t[]){ 105, 60, 195, 62 }, 2);
    poly((const int16_t[]){ 150, 18, 148, 104 }, 2);                                  /* + */
    CHECK_EQ(recognize(MASK_ALL, &r), CLS_PLUS);

    stroke_clear(&s);
    poly((const int16_t[]){ 100, 58, 140, 60, 190, 59 }, 3);                          /* − */
    CHECK_EQ(recognize(MASK_ALL, &r), CLS_MINUS);

    stroke_clear(&s);
    poly((const int16_t[]){ 115, 25, 185, 95 }, 2);
    poly((const int16_t[]){ 183, 27, 117, 97 }, 2);                                   /* × */
    CHECK_EQ(recognize(MASK_ALL, &r), CLS_TIMES);

    stroke_clear(&s);
    poly((const int16_t[]){ 105, 60, 195, 60 }, 2);
    poly((const int16_t[]){ 150, 30, 151, 31 }, 2);
    poly((const int16_t[]){ 150, 90, 151, 91 }, 2);                                   /* ÷ */
    CHECK_EQ(recognize(MASK_ALL, &r), CLS_DIVIDE);

    stroke_clear(&s);
    poly((const int16_t[]){ 105, 45, 195, 46 }, 2);
    poly((const int16_t[]){ 107, 78, 193, 77 }, 2);                                   /* = */
    CHECK_EQ(recognize(MASK_ALL, &r), CLS_EQUALS);

    /* the same '-' in problem mode cannot become an operator */
    stroke_clear(&s);
    poly((const int16_t[]){ 100, 58, 140, 60, 190, 59 }, 3);
    recog_strokes(&s, work, MASK_DIGITS, &r);
    CHECK(r.cls < 10);
}
