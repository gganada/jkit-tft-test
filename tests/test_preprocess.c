#include <math.h>
#include <stdio.h>
#include <string.h>
#include "test.h"
#include "preprocess.h"

static stroke_buf_t s;
static uint8_t work[PP_WORK_BYTES];

static void poly(const int16_t *xy, int n)
{
    for (int i = 0; i < n; i++) stroke_add(&s, xy[2 * i], xy[2 * i + 1]);
    stroke_pen_up(&s);
}

static void ellipse(int cx, int cy, int rx, int ry)
{
    for (int i = 0; i <= 64; i++) {
        double a = 2 * M_PI * i / 64;
        stroke_add(&s, (int16_t)lround(cx + rx * cos(a)), (int16_t)lround(cy + ry * sin(a)));
    }
    stroke_pen_up(&s);
}

typedef struct { int x0, y0, x1, y1; double cx, cy; int maxv; long sum; } stats_t;

static stats_t stats(const uint8_t *img)
{
    stats_t st = { PP_SIZE, PP_SIZE, -1, -1, 0, 0, 0, 0 };
    double sx = 0, sy = 0;
    for (int y = 0; y < PP_SIZE; y++)
        for (int x = 0; x < PP_SIZE; x++) {
            int v = img[y * PP_SIZE + x];
            if (!v) continue;
            if (x < st.x0) st.x0 = x;
            if (x > st.x1) st.x1 = x;
            if (y < st.y0) st.y0 = y;
            if (y > st.y1) st.y1 = y;
            if (v > st.maxv) st.maxv = v;
            st.sum += v;
            sx += v * (x + 0.5);
            sy += v * (y + 0.5);
        }
    if (st.sum) { st.cx = sx / st.sum; st.cy = sy / st.sum; }
    return st;
}

static void dump(const char *name, const uint8_t *img)
{
    char path[128];
    snprintf(path, sizeof(path), "build/test/pp_%s.pgm", name);
    FILE *f = fopen(path, "wb");
    if (!f) return;
    fprintf(f, "P5\n%d %d\n255\n", PP_SIZE, PP_SIZE);
    fwrite(img, 1, PP_PIXELS, f);
    fclose(f);
}

static const uint8_t *run(const char *name)
{
    const uint8_t *img = preprocess(&s, work);
    if (img) dump(name, img);
    return img;
}

SUITE(preprocess)
{
    const uint8_t *img;
    stats_t st;

    /* nothing written, a tap, a tiny scribble: nothing to recognize */
    stroke_clear(&s);
    CHECK(preprocess(&s, work) == 0);
    stroke_add(&s, 50, 50); stroke_pen_up(&s);
    CHECK(preprocess(&s, work) == 0);
    stroke_clear(&s);
    poly((const int16_t[]){ 50, 50, 52, 52 }, 2);
    CHECK(preprocess(&s, work) == 0);

    /* '1': a vertical line fills the 20 px height, thin, centred */
    stroke_clear(&s);
    poly((const int16_t[]){ 150, 10, 152, 105 }, 2);
    CHECK((img = run("one")) != 0);
    st = stats(img);
    CHECK_EQ(st.y1 - st.y0 + 1, PP_BOX);
    CHECK(st.x1 - st.x0 + 1 <= 4);
    CHECK_NEAR(st.cx, 14, 0.6);
    CHECK_NEAR(st.cy, 14, 0.6);
    CHECK_EQ(st.maxv, 255);

    /* minus: a horizontal line fills the 20 px width */
    stroke_clear(&s);
    poly((const int16_t[]){ 40, 60, 140, 61 }, 2);
    CHECK((img = run("minus")) != 0);
    st = stats(img);
    CHECK_EQ(st.x1 - st.x0 + 1, PP_BOX);
    CHECK(st.y1 - st.y0 + 1 <= 4);
    CHECK_NEAR(st.cy, 14, 0.6);

    /* '0': round, hollow, centred */
    stroke_clear(&s);
    ellipse(150, 60, 35, 45);
    CHECK((img = run("zero")) != 0);
    st = stats(img);
    CHECK_EQ(st.y1 - st.y0 + 1, PP_BOX);
    CHECK(st.x1 - st.x0 + 1 >= 14 && st.x1 - st.x0 + 1 <= 17);   /* 70:90 aspect kept */
    CHECK_EQ(img[14 * PP_SIZE + 14], 0);
    CHECK_NEAR(st.cx, 14, 0.6);
    CHECK_NEAR(st.cy, 14, 0.6);

    /* '=': two bars with empty rows between them */
    stroke_clear(&s);
    poly((const int16_t[]){ 60, 40, 160, 40 }, 2);
    poly((const int16_t[]){ 60, 75, 160, 75 }, 2);
    CHECK((img = run("equals")) != 0);
    st = stats(img);
    int empty_rows = 0;
    for (int y = st.y0; y <= st.y1; y++) {
        int any = 0;
        for (int x = 0; x < PP_SIZE; x++) any |= img[y * PP_SIZE + x];
        empty_rows += !any;
    }
    CHECK(empty_rows >= 2);

    /* '7': top-heavy, the centre of mass is still put at the field centre */
    stroke_clear(&s);
    poly((const int16_t[]){ 100, 15, 180, 15, 130, 110 }, 3);
    CHECK((img = run("seven")) != 0);
    st = stats(img);
    CHECK_NEAR(st.cx, 14, 0.6);
    CHECK_NEAR(st.cy, 14, 0.6);
    CHECK(st.y0 >= 0 && st.y1 < PP_SIZE);

    /* '+' and the multiplication sign */
    stroke_clear(&s);
    poly((const int16_t[]){ 100, 60, 180, 60 }, 2);
    poly((const int16_t[]){ 140, 20, 140, 100 }, 2);
    CHECK(run("plus") != 0);
    stroke_clear(&s);
    poly((const int16_t[]){ 110, 30, 170, 90 }, 2);
    poly((const int16_t[]){ 170, 30, 110, 90 }, 2);
    CHECK(run("times") != 0);

    /* the same writing at another place and size gives the same image */
    uint8_t a[PP_PIXELS];
    stroke_clear(&s);
    poly((const int16_t[]){ 20, 10, 60, 10, 35, 58 }, 3);
    memcpy(a, preprocess(&s, work), PP_PIXELS);
    stroke_clear(&s);
    poly((const int16_t[]){ 200, 20, 280, 20, 230, 116 }, 3);
    img = preprocess(&s, work);
    int diff = 0;
    for (int i = 0; i < PP_PIXELS; i++) diff += abs(a[i] - img[i]) > 64;
    CHECK(diff <= 12);
}
