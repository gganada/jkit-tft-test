#include <string.h>
#include "preprocess.h"

/* ---- 80x80 bit grid ---- */
static void dot(uint8_t *grid, int16_t cx, int16_t cy)
{
    const int16_t r = PP_PEN_RADIUS, r2 = PP_PEN_RADIUS * PP_PEN_RADIUS + PP_PEN_RADIUS;
    for (int16_t dy = -r; dy <= r; dy++) {
        int16_t y = (int16_t)(cy + dy);
        if (y < 0 || y >= PP_GRID) continue;
        for (int16_t dx = -r; dx <= r; dx++) {
            int16_t x = (int16_t)(cx + dx);
            if (x < 0 || x >= PP_GRID || dx * dx + dy * dy > r2) continue;
            grid[y * (PP_GRID / 8) + x / 8] |= (uint8_t)(0x80 >> (x & 7));
        }
    }
}

static void line(uint8_t *grid, int16_t x0, int16_t y0, int16_t x1, int16_t y1)
{
    int16_t dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1;
    int16_t dy = y1 > y0 ? y0 - y1 : y1 - y0, sy = y0 < y1 ? 1 : -1;
    int16_t err = (int16_t)(dx + dy);
    for (;;) {
        dot(grid, x0, y0);
        if (x0 == x1 && y0 == y1) break;
        int16_t e2 = (int16_t)(2 * err);
        if (e2 >= dy) { err = (int16_t)(err + dy); x0 = (int16_t)(x0 + sx); }
        if (e2 <= dx) { err = (int16_t)(err + dx); y0 = (int16_t)(y0 + sy); }
    }
}

static uint8_t bits_in_block(const uint8_t *grid, uint8_t bx, uint8_t by)
{
    uint8_t n = 0;
    for (uint8_t y = 0; y < PP_SS; y++) {
        uint8_t byte = grid[(by * PP_SS + y) * (PP_GRID / 8) + (bx * PP_SS) / 8];
        uint8_t nib = (bx & 1) ? (byte & 0x0F) : (byte >> 4);      /* PP_SS = 4: half a byte */
        n = (uint8_t)(n + ((nib & 1) + ((nib >> 1) & 1) + ((nib >> 2) & 1) + ((nib >> 3) & 1)));
    }
    return n;
}

uint8_t *preprocess(const stroke_buf_t *s, uint8_t *work)
{
    int16_t x0, y0, x1, y1;
    if (!stroke_bbox(s, &x0, &y0, &x1, &y1)) return 0;
    int16_t w = (int16_t)(x1 - x0), h = (int16_t)(y1 - y0);
    int16_t extent = w > h ? w : h;
    if (extent < PP_MIN_EXTENT) return 0;

    uint8_t *grid = work;                       /* 800 bytes */
    uint8_t *gray = work + PP_GRID_BYTES;       /* 400 bytes */
    memset(grid, 0, PP_GRID_BYTES);

    /* map canvas -> grid: the centerline box spans `span` grid px, centered */
    const int16_t span = PP_GRID - 1 - 2 * PP_PEN_RADIUS;
    int32_t offx = (int32_t)(PP_GRID - 1) * extent - (int32_t)w * span;   /* x 2*extent */
    int32_t offy = (int32_t)(PP_GRID - 1) * extent - (int32_t)h * span;

#define GX(x) ((int16_t)((((int32_t)((x) - x0) * span) * 2 + offx + extent) / (2 * extent)))
#define GY(y) ((int16_t)((((int32_t)((y) - y0) * span) * 2 + offy + extent) / (2 * extent)))

    uint8_t have_prev = 0;
    int16_t px = 0, py = 0;
    for (uint16_t i = 0; i < s->n; i++) {
        uint16_t p = s->pts[i];
        if (stroke_is_up(p)) { have_prev = 0; continue; }
        int16_t gx = GX(stroke_x(p)), gy = GY(stroke_y(p));
        if (have_prev) line(grid, px, py, gx, gy);
        else           dot(grid, gx, gy);
        px = gx; py = gy; have_prev = 1;
    }
#undef GX
#undef GY

    /* 4x4 blocks -> 20x20 gray, with the center of mass */
    uint32_t sum = 0, sx = 0, sy = 0;
    for (uint8_t by = 0; by < PP_BOX; by++)
        for (uint8_t bx = 0; bx < PP_BOX; bx++) {
            uint8_t n = bits_in_block(grid, bx, by);
            uint8_t v = (uint8_t)(n == 16 ? 255 : n * 16);
            gray[by * PP_BOX + bx] = v;
            sum += v;
            sx += (uint32_t)v * (2 * bx + 1);       /* 2x pixel centre */
            sy += (uint32_t)v * (2 * by + 1);
        }
    if (sum == 0) return 0;

    /* place the box so the centre of mass lands on (14, 14):
       off = 14 - com = (28 * sum - sx) / (2 * sum), rounded, kept inside the field */
    int32_t ssum = (int32_t)sum;
    int32_t nx = (PP_SIZE + 1) * ssum - (int32_t)sx, ny = (PP_SIZE + 1) * ssum - (int32_t)sy;
    /* floor division (numerators may be negative before clamping) */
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
