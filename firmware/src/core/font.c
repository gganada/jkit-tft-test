#include "font.h"
#include "compat.h"

static uint8_t rd(const char *p, uint8_t pgm)
{
    return pgm ? pgm_read_byte(p) : (uint8_t)*p;
}

uint16_t utf8_next(const char **s, uint8_t pgm)
{
    const char *p = *s;
    uint8_t c = rd(p, pgm);
    if (c == 0) return 0;
    p++;

    uint16_t cp;
    uint8_t extra;
    if (c < 0x80)                { *s = p; return c; }
    else if ((c & 0xE0) == 0xC0) { cp = c & 0x1F; extra = 1; }
    else if ((c & 0xF0) == 0xE0) { cp = c & 0x0F; extra = 2; }
    else {                                       /* stray continuation or 4-byte form */
        while ((rd(p, pgm) & 0xC0) == 0x80) p++;
        *s = p;
        return 0xFFFD;
    }
    while (extra--) {
        uint8_t n = rd(p, pgm);
        if ((n & 0xC0) != 0x80) { *s = p; return 0xFFFD; }   /* truncated sequence */
        cp = (uint16_t)((cp << 6) | (n & 0x3F));
        p++;
    }
    *s = p;
    return cp;
}

static void read_glyph(const glyph_t *src, glyph_t *g)
{
    memcpy_P(g, src, sizeof(*g));
}

uint8_t font_glyph(const font_t *f, uint16_t cp, glyph_t *g)
{
    int16_t lo = 0, hi = (int16_t)f->count - 1;
    while (lo <= hi) {
        int16_t mid = (int16_t)((lo + hi) / 2);
        uint16_t c = pgm_read_word(&f->glyphs[mid].cp);
        if (c == cp) { read_glyph(&f->glyphs[mid], g); return 1; }
        if (c < cp) lo = (int16_t)(mid + 1);
        else        hi = (int16_t)(mid - 1);
    }
    if (cp != FONT_FALLBACK_CP && font_glyph(f, FONT_FALLBACK_CP, g)) return 0;
    memset(g, 0, sizeof(*g));                       /* font without '?': empty glyph */
    return 0;
}

uint8_t font_pixel(const font_t *f, const glyph_t *g, uint8_t x, uint8_t y)
{
    uint16_t stride = (uint16_t)((g->w + 3) / 4);
    uint8_t b = pgm_read_byte(f->bits + g->offset + (uint16_t)y * stride + x / 4);
    return (uint8_t)((b >> (6 - 2 * (x & 3))) & 3);
}

static uint16_t width(const font_t *f, const char *s, uint8_t pgm)
{
    uint16_t w = 0, cp;
    glyph_t g;
    while ((cp = utf8_next(&s, pgm)) != 0) {
        font_glyph(f, cp, &g);
        w += g.adv;
    }
    return w;
}

uint16_t font_text_width(const font_t *f, const char *s)   { return width(f, s, 0); }
uint16_t font_text_width_P(const font_t *f, const char *s) { return width(f, s, 1); }
