/*
 * gfx.h - drawing helpers on top of the LCD driver: lines, outlines, rounded
 * boxes, anti-aliased text (2 bpp fonts blended onto a known background color).
 */
#ifndef GFX_H
#define GFX_H

#include <stdint.h>
#include "font.h"

typedef struct { int16_t x, y, w, h; } rect_t;

typedef enum { ALIGN_LEFT, ALIGN_CENTER, ALIGN_RIGHT } align_t;

void gfx_hline(int16_t x, int16_t y, int16_t w, uint16_t c);
void gfx_vline(int16_t x, int16_t y, int16_t h, uint16_t c);
void gfx_rect(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t t, uint16_t c);
void gfx_dashed_rect(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t dash, uint8_t gap, uint16_t c);

/* Rounded box: corners outside the radius get bg, a border of width bw, fill inside. */
void gfx_round_rect(rect_t r, uint8_t radius, uint8_t bw, uint16_t border, uint16_t fill, uint16_t bg);

/* Line drawn with a square pen of side (2 * half + 1), e.g. for handwriting. */
void gfx_thick_line(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t half, uint16_t c);

/* Text: (x, y) is the top-left of the line box. Returns the x after the text. */
int16_t gfx_text(int16_t x, int16_t y, const font_t *f, const char *s, uint16_t fg, uint16_t bg);
int16_t gfx_text_P(int16_t x, int16_t y, const font_t *f, const char *s, uint16_t fg, uint16_t bg);

/* Clears box r with bg, then draws one line of text vertically centered. */
void gfx_text_box(rect_t r, const font_t *f, const char *s, align_t a, uint16_t fg, uint16_t bg);
void gfx_text_box_P(rect_t r, const font_t *f, const char *s, align_t a, uint16_t fg, uint16_t bg);

uint16_t gfx_blend(uint16_t bg, uint16_t fg, uint8_t num, uint8_t den);

/* Grayscale image (0 = background ... 255 = ink) drawn as dark ink on white,
 * each pixel enlarged to scale x scale. */
void gfx_gray_image(int16_t x, int16_t y, const uint8_t *img, uint8_t w, uint8_t h, uint8_t scale);

#endif
