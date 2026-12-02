/*
 * preprocess.c - see preprocess.h
 *
 * Written for the 8-bit AVR (measured with tools/bench, `make bench`):
 *  - canvas -> grid mapping in Q8 fixed point: one division per character, a
 *    16-bit multiply per point ((x - x0) <= extent, so the product stays below
 *    span * 256 + extent and fits 16 bits)
 *  - the round pen is a precomputed list of row spans OR-ed into the bit grid
 *    with byte masks (no per-pixel distance test, no variable shifts)
 *  - 4x4 block counts with a nibble popcount table, 8x8-bit products for the
 *    centre of mass
 */
#include <string.h>
#include "preprocess.h"

#define ROW_BYTES (PP_GRID / 8)
#define R PP_PEN_RADIUS

static const uint8_t lmask[8] = { 0xFF, 0x7F, 0x3F, 0x1F, 0x0F, 0x07, 0x03, 0x01 };
static const uint8_t rmask[8] = { 0x80, 0xC0, 0xE0, 0xF0, 0xF8, 0xFC, 0xFE, 0xFF };
static const uint8_t popcount4[16] = { 0, 1, 1, 2, 1, 2, 2, 3, 1, 2, 2, 3, 2, 3, 3, 4 };

/* half width of the pen disc on each row dy = -R..R: x^2 + y^2 <= R^2 + R */
static uint8_t half_w[2 * R + 1];

static void make_pen(void)
{
    for (int8_t dy = -R; dy <= R; dy++) {
        uint8_t w = 0;
        while ((int16_t)(w + 1) * (w + 1) + dy * dy <= R * R + R) w++;
        half_w[dy + R] = w;
    }
}

/* stamps the pen disc; the centre is always in [R, PP_GRID-1-R], so no clipping */
static void dot(uint8_t *grid, uint8_t cx, uint8_t cy)
{
    uint8_t *row = grid + (uint16_t)(cy - R) * ROW_BYTES;
    for (uint8_t k = 0; k <= 2 * R; k++, row += ROW_BYTES) {
        uint8_t xa = (uint8_t)(cx - half_w[k]), xb = (uint8_t)(cx + half_w[k]);
        uint8_t a = xa >> 3, b = xb >> 3;
        if (a == b) {
            row[a] |= lmask[xa & 7] & rmask[xb & 7];
        } else {
            row[a] |= lmask[xa & 7];
            for (uint8_t i = (uint8_t)(a + 1); i < b; i++) row[i] = 0xFF;
            row[b] |= rmask[xb & 7];
        }
    }
}

/* A disc every PP_PEN_STEP grid px along the segment (and at its end); the start
 * was stamped by the previous call. With radius 4 and step 2 the union of the
 * discs differs from the swept pen by less than 0.13 grid px (0.03 output px). */
#define PP_PEN_STEP 2

static void line(uint8_t *grid, uint8_t x0, uint8_t y0, uint8_t x1, uint8_t y1)
{
    int8_t dx = (int8_t)(x1 > x0 ? x1 - x0 : x0 - x1), sx = x0 < x1 ? 1 : -1;
    int8_t dy = (int8_t)(y1 > y0 ? y0 - y1 : y1 - y0), sy = y0 < y1 ? 1 : -1;
    int16_t err = dx + dy;
    uint8_t k = 0;
    while (x0 != x1 || y0 != y1) {
        int16_t e2 = (int16_t)(2 * err);
        if (e2 >= dy) { err = (int16_t)(err + dy); x0 = (uint8_t)(x0 + sx); }
        if (e2 <= dx) { err = (int16_t)(err + dx); y0 = (uint8_t)(y0 + sy); }
        if (++k == PP_PEN_STEP || (x0 == x1 && y0 == y1)) {
            dot(grid, x0, y0);
            k = 0;
        }
    }
}

static uint8_t clamp_grid(uint16_t v)
{
    return v < R ? R : (v > PP_GRID - 1 - R ? PP_GRID - 1 - R : (uint8_t)v);
}

uint8_t *preprocess(const stroke_buf_t *s, uint8_t *work)
{
    int16_t x0, y0, x1, y1;
    if (!stroke_bbox(s, &x0, &y0, &x1, &y1)) return 0;
    uint16_t w = (uint16_t)(x1 - x0), h = (uint16_t)(y1 - y0);
    uint16_t extent = w > h ? w : h;
    if (extent < PP_MIN_EXTENT) return 0;

    if (!half_w[R]) make_pen();
    uint8_t *grid = work;                       /* 800 bytes */
    uint8_t *gray = work + PP_GRID_BYTES;       /* 400 bytes */
    memset(grid, 0, PP_GRID_BYTES);

    /* canvas -> grid: the centreline box spans `span` grid px and is centred;
       g = ((v - v0) * scale + base) >> 8 with scale = span / extent in Q8 */
    const uint16_t span = PP_GRID - 1 - 2 * R;
    uint16_t scale = (uint16_t)(((uint32_t)span * 256 + extent / 2) / extent);
    uint16_t basex = (uint16_t)((((PP_GRID - 1) * 256u) - w * scale) / 2 + 128);
    uint16_t basey = (uint16_t)((((PP_GRID - 1) * 256u) - h * scale) / 2 + 128);

    uint8_t have_prev = 0;
    uint8_t px = 0, py = 0;
    for (uint16_t i = 0; i < s->n; i++) {
        uint16_t p = s->pts[i];
        if (stroke_is_up(p)) { have_prev = 0; continue; }
        uint8_t gx = clamp_grid((uint16_t)((uint16_t)(stroke_x(p) - x0) * scale + basex) >> 8);
        uint8_t gy = clamp_grid((uint16_t)((uint16_t)(stroke_y(p) - y0) * scale + basey) >> 8);
        if (have_prev) line(grid, px, py, gx, gy);
        else           dot(grid, gx, gy);
        px = gx; py = gy; have_prev = 1;
    }

    /* 4x4 blocks -> 20x20 gray levels, with the centre of mass; one grid byte
       holds the rows of two neighbouring blocks (PP_SS = 4) */
    uint32_t sum = 0, sx = 0, sy = 0;
    uint8_t *g = gray;
    for (uint8_t by = 0; by < PP_BOX; by++) {
        const uint8_t *rows = grid + (uint16_t)by * PP_SS * ROW_BYTES;
        uint16_t row_sum = 0;
        for (uint8_t col = 0; col < ROW_BYTES; col++, g += 2) {
            uint8_t b0 = rows[col], b1 = rows[col + ROW_BYTES];
            uint8_t b2 = rows[col + 2 * ROW_BYTES], b3 = rows[col + 3 * ROW_BYTES];
            if (!(b0 | b1 | b2 | b3)) { g[0] = g[1] = 0; continue; }
            uint8_t hi = (uint8_t)(popcount4[b0 >> 4] + popcount4[b1 >> 4] + popcount4[b2 >> 4] + popcount4[b3 >> 4]);
            uint8_t lo = (uint8_t)(popcount4[b0 & 15] + popcount4[b1 & 15] + popcount4[b2 & 15] + popcount4[b3 & 15]);
            uint8_t vh = (uint8_t)(hi == 16 ? 255 : hi * 16), vl = (uint8_t)(lo == 16 ? 255 : lo * 16);
            g[0] = vh;
            g[1] = vl;
            row_sum += (uint16_t)vh + vl;
            /* x centres (2x): 4*col + 1 and 4*col + 3 */
            sx += (uint16_t)vh * (uint8_t)(4 * col + 1) + (uint16_t)vl * (uint8_t)(4 * col + 3);
        }
        sum += row_sum;
        sy += (uint32_t)row_sum * (uint8_t)(2 * by + 1);
    }
    if (sum == 0) return 0;

    /* place the box so the centre of mass lands on (14, 14):
       off = floor(14.5 - com) = floor(((PP_SIZE + 1) * sum - s2) / (2 * sum)), kept inside the field */
    int32_t ssum = (int32_t)sum;
    int32_t nx = (PP_SIZE + 1) * ssum - (int32_t)sx, ny = (PP_SIZE + 1) * ssum - (int32_t)sy;
    int16_t ox = (int16_t)(nx >= 0 ? nx / (2 * ssum) : -((-nx + 2 * ssum - 1) / (2 * ssum)));
    int16_t oy = (int16_t)(ny >= 0 ? ny / (2 * ssum) : -((-ny + 2 * ssum - 1) / (2 * ssum)));
    if (ox < 0) ox = 0;
    if (ox > PP_SIZE - PP_BOX) ox = PP_SIZE - PP_BOX;
    if (oy < 0) oy = 0;
    if (oy > PP_SIZE - PP_BOX) oy = PP_SIZE - PP_BOX;

    /* the bit grid is no longer needed: write the 28x28 result over it */
    uint8_t *out = work;
    memset(out, 0, PP_PIXELS);
    for (uint8_t y = 0; y < PP_BOX; y++)
        memcpy(out + (oy + y) * PP_SIZE + ox, gray + y * PP_BOX, PP_BOX);
    return out;
}
