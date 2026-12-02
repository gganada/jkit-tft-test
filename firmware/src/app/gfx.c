#include <stdlib.h>
#include "board.h"
#include "lcd.h"
#include "gfx.h"

void gfx_hline(int16_t x, int16_t y, int16_t w, uint16_t c) { lcd_fill_rect(x, y, w, 1, c); }
void gfx_vline(int16_t x, int16_t y, int16_t h, uint16_t c) { lcd_fill_rect(x, y, 1, h, c); }

void gfx_rect(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t t, uint16_t c)
{
    lcd_fill_rect(x, y, w, t, c);
    lcd_fill_rect(x, y + h - t, w, t, c);
    lcd_fill_rect(x, y + t, t, h - 2 * t, c);
    lcd_fill_rect(x + w - t, y + t, t, h - 2 * t, c);
}

void gfx_dashed_rect(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t dash, uint8_t gap, uint16_t c)
{
    for (int16_t i = 0; i < w; i += dash + gap) {
        int16_t n = (i + dash > w) ? w - i : dash;
        lcd_fill_rect(x + i, y, n, 1, c);
        lcd_fill_rect(x + i, y + h - 1, n, 1, c);
    }
    for (int16_t i = 0; i < h; i += dash + gap) {
        int16_t n = (i + dash > h) ? h - i : dash;
        lcd_fill_rect(x, y + i, 1, n, c);
        lcd_fill_rect(x + w - 1, y + i, 1, n, c);
    }
}

uint16_t gfx_blend(uint16_t bg, uint16_t fg, uint8_t num, uint8_t den)
{
    int16_t br = bg >> 11, bgc = (bg >> 5) & 0x3F, bb = bg & 0x1F;
    int16_t fr = fg >> 11, fgc = (fg >> 5) & 0x3F, fb = fg & 0x1F;
    int16_t r = br + (int16_t)((fr - br) * num / den);
    int16_t g = bgc + (int16_t)((fgc - bgc) * num / den);
    int16_t b = bb + (int16_t)((fb - bb) * num / den);
    return (uint16_t)((r << 11) | (g << 5) | b);
}

/* columns to skip at a corner row that is dy rows away from the circle centre */
static uint8_t corner_inset(uint8_t radius, uint8_t row)
{
    int16_t dy = (int16_t)radius - row;           /* 1..radius */
    int16_t r2 = (int16_t)radius * radius;
    int16_t x = 0;
    while ((int16_t)(x + 1) * (x + 1) + dy * dy <= r2 + radius / 2) x++;
    return (uint8_t)(radius - x);
}

static void round_fill(rect_t r, uint8_t radius, uint16_t c, uint16_t bg, uint8_t paint_bg)
{
    for (int16_t j = 0; j < r.h; j++) {
        uint8_t inset = 0;
        if (j < radius)               inset = corner_inset(radius, (uint8_t)j);
        else if (j >= r.h - radius)   inset = corner_inset(radius, (uint8_t)(r.h - 1 - j));
        if (inset && paint_bg) {
            lcd_fill_rect(r.x, r.y + j, inset, 1, bg);
            lcd_fill_rect(r.x + r.w - inset, r.y + j, inset, 1, bg);
        }
        lcd_fill_rect(r.x + inset, r.y + j, r.w - 2 * inset, 1, c);
    }
}

void gfx_round_rect(rect_t r, uint8_t radius, uint8_t bw, uint16_t border, uint16_t fill, uint16_t bg)
{
    if (radius * 2 > r.h) radius = (uint8_t)(r.h / 2);
    if (radius * 2 > r.w) radius = (uint8_t)(r.w / 2);
    if (bw == 0) {
        round_fill(r, radius, fill, bg, 1);
        return;
    }
    round_fill(r, radius, border, bg, 1);
    rect_t in = { r.x + bw, r.y + bw, r.w - 2 * bw, r.h - 2 * bw };
    round_fill(in, radius > bw ? (uint8_t)(radius - bw) : 0, fill, border, 0);
}

void gfx_thick_line(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t half, uint16_t c)
{
    int16_t dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int16_t dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int16_t err = dx + dy, side = (int16_t)(2 * half + 1);
    for (;;) {
        lcd_fill_rect(x0 - half, y0 - half, side, side, c);
        if (x0 == x1 && y0 == y1) break;
        int16_t e2 = (int16_t)(2 * err);
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

/* ---------------- text ---------------- */
static void draw_glyph(int16_t x, int16_t y, const font_t *f, const glyph_t *g, const uint16_t pal[4])
{
    int16_t gx = x + g->xoff, gy = y + g->yoff;
    if (g->w == 0 || g->h == 0) return;
    /* visible part of the glyph box */
    int16_t c0 = gx < 0 ? -gx : 0, r0 = gy < 0 ? -gy : 0;
    int16_t c1 = gx + g->w > LCD_W ? LCD_W - gx : g->w;
    int16_t r1 = gy + g->h > LCD_H ? LCD_H - gy : g->h;
    if (c0 >= c1 || r0 >= r1) return;
    lcd_begin(gx + c0, gy + r0, c1 - c0, r1 - r0);
    for (int16_t yy = r0; yy < r1; yy++)
        for (int16_t xx = c0; xx < c1; xx++)
            lcd_push(pal[font_pixel(f, g, (uint8_t)xx, (uint8_t)yy)], 1);
    lcd_end();
}

static int16_t text(int16_t x, int16_t y, const font_t *f, const char *s, uint8_t pgm, uint16_t fg, uint16_t bg)
{
    uint16_t pal[4] = { bg, gfx_blend(bg, fg, 1, 3), gfx_blend(bg, fg, 2, 3), fg };
    uint16_t cp;
    glyph_t g;
    while ((cp = utf8_next(&s, pgm)) != 0) {
        font_glyph(f, cp, &g);
        draw_glyph(x, y, f, &g, pal);
        x += g.adv;
    }
    return x;
}

int16_t gfx_text(int16_t x, int16_t y, const font_t *f, const char *s, uint16_t fg, uint16_t bg)
{
    return text(x, y, f, s, 0, fg, bg);
}

int16_t gfx_text_P(int16_t x, int16_t y, const font_t *f, const char *s, uint16_t fg, uint16_t bg)
{
    return text(x, y, f, s, 1, fg, bg);
}

static void text_box(rect_t r, const font_t *f, const char *s, uint8_t pgm, align_t a, uint16_t fg, uint16_t bg)
{
    lcd_fill_rect(r.x, r.y, r.w, r.h, bg);
    int16_t w = (int16_t)(pgm ? font_text_width_P(f, s) : font_text_width(f, s));
    int16_t x = r.x;
    if (a == ALIGN_CENTER)     x = r.x + (r.w - w) / 2;
    else if (a == ALIGN_RIGHT) x = r.x + r.w - w;
    int16_t y = r.y + (r.h - (int16_t)f->height) / 2;
    text(x, y, f, s, pgm, fg, bg);
}

void gfx_text_box(rect_t r, const font_t *f, const char *s, align_t a, uint16_t fg, uint16_t bg)
{
    text_box(r, f, s, 0, a, fg, bg);
}

void gfx_text_box_P(rect_t r, const font_t *f, const char *s, align_t a, uint16_t fg, uint16_t bg)
{
    text_box(r, f, s, 1, a, fg, bg);
}

void gfx_gray_image(int16_t x, int16_t y, const uint8_t *img, uint8_t w, uint8_t h, uint8_t scale)
{
    lcd_begin(x, y, (int16_t)(w * scale), (int16_t)(h * scale));
    for (uint8_t r = 0; r < h; r++)
        for (uint8_t k = 0; k < scale; k++)
            for (uint8_t col = 0; col < w; col++) {
                uint8_t v = (uint8_t)(255 - img[r * w + col]);
                lcd_push(RGB565(v, v, v), scale);
            }
    lcd_end();
}
