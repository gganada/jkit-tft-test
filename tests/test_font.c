#include <string.h>
#include "test.h"
#include "font.h"

static uint16_t decode_one(const char *s, const char **end)
{
    uint16_t cp = utf8_next(&s, 0);
    if (end) *end = s;
    return cp;
}

static void check_font_tables(const font_t *f)
{
    glyph_t g;
    for (uint16_t i = 0; i < f->count; i++) {
        /* sorted, unique */
        if (i) CHECK(f->glyphs[i - 1].cp < f->glyphs[i].cp);
        /* bitmap inside the array */
        uint32_t end = f->glyphs[i].offset + (uint32_t)f->glyphs[i].h * ((f->glyphs[i].w + 3) / 4);
        CHECK(end <= f->bits_len);
        /* binary search finds every glyph */
        CHECK_EQ(font_glyph(f, f->glyphs[i].cp, &g), 1);
        CHECK_EQ(g.cp, f->glyphs[i].cp);
        /* glyph box fits in the line box (small descender overhang allowed) */
        CHECK(g.yoff + g.h <= f->height + 2);
    }
}

static int has(const font_t *f, uint16_t cp)
{
    glyph_t g;
    return font_glyph(f, cp, &g);
}

SUITE(font)
{
    const char *end;

    /* UTF-8 decoding */
    CHECK_EQ(decode_one("A", &end), 'A');
    CHECK_EQ(decode_one("\xC3\x97", &end), 0x00D7);             /* × */
    CHECK_EQ(*end, 0);
    CHECK_EQ(decode_one("\xED\x95\x9C", &end), 0xD55C);         /* 한 */
    CHECK_EQ(*end, 0);
    CHECK_EQ(decode_one("\xE2\x88\x92", &end), 0x2212);         /* − */
    CHECK_EQ(decode_one("", &end), 0);
    CHECK_EQ(decode_one("\x80" "A", &end), 0xFFFD);             /* stray continuation */
    CHECK_EQ(*end, 'A');
    CHECK_EQ(decode_one("\xED\x95" "A", &end), 0xFFFD);         /* truncated */
    CHECK_EQ(*end, 'A');
    CHECK_EQ(decode_one("\xF0\x9F\x98\x80" "A", &end), 0xFFFD); /* outside the BMP */
    CHECK_EQ(*end, 'A');

    /* walking a mixed string */
    const char *s = "7 \xC3\x97 8";
    uint16_t cps[8];
    int n = 0;
    uint16_t cp;
    while ((cp = utf8_next(&s, 0)) != 0 && n < 8) cps[n++] = cp;
    CHECK_EQ(n, 5);
    CHECK_EQ(cps[2], 0x00D7);

    /* generated tables are consistent */
    check_font_tables(&font_12);
    check_font_tables(&font_16);
    check_font_tables(&font_16b);
    check_font_tables(&font_32b);

    /* the big font has everything the problem and calculator lines show */
    const char *big = "0123456789+=?";
    for (const char *p = big; *p; p++) CHECK(has(&font_32b, (uint8_t)*p));
    CHECK(has(&font_32b, 0x2212));
    CHECK(has(&font_32b, 0x00D7));
    CHECK(has(&font_32b, 0x00F7));

    /* text fonts cover ASCII */
    for (uint16_t c = 0x20; c < 0x7F; c++) {
        CHECK(has(&font_12, c));
        CHECK(has(&font_16, c));
        CHECK(has(&font_16b, c));
    }

    /* missing glyph falls back to '?' */
    glyph_t g, q;
    CHECK_EQ(font_glyph(&font_16, 0x4E00, &g), 0);
    font_glyph(&font_16, '?', &q);
    CHECK_EQ(g.cp, q.cp);

    /* width is the sum of advances */
    glyph_t g7, gx;
    font_glyph(&font_32b, '7', &g7);
    font_glyph(&font_32b, 0x00D7, &gx);
    CHECK_EQ(font_text_width(&font_32b, "7\xC3\x97" "7"), 2 * g7.adv + gx.adv);
    CHECK_EQ(font_text_width_P(&font_32b, "77"), 2 * g7.adv);
    CHECK_EQ(font_text_width(&font_16, ""), 0);

    /* minus is derived from the bar of '+': same width, one short bar */
    glyph_t plus, minus;
    font_glyph(&font_32b, '+', &plus);
    font_glyph(&font_32b, 0x2212, &minus);
    CHECK_EQ(minus.w, plus.w);
    CHECK(minus.h > 0 && minus.h < plus.h / 2);
}
