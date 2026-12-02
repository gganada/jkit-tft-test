#include <math.h>
#include "sim_scenes.h"
#include "sim_strokes.h"
#include "layout.h"

/* canvas-relative strokes from tests/test_recog.c, shifted to the pad on the screen */
#define OX (PAD_INNER.x)
#define OY (PAD_INNER.y)

static void stroke(const int *xy, int n)
{
    int pts[2 * 64];
    for (int i = 0; i < n; i++) {
        pts[2 * i] = xy[2 * i] + OX;
        pts[2 * i + 1] = xy[2 * i + 1] + OY;
    }
    sim_write(pts, n);
}

void sim_write_stroke_only(char ch)
{
    switch (ch) {
    case '1': stroke((const int[]){ 150, 12, 151, 60, 150, 104 }, 3); break;
    case '7': stroke((const int[]){ 110, 18, 175, 16, 160, 45, 140, 80, 128, 105 }, 5); break;
    case '0': {
        int pts[2 * 49];
        for (int i = 0; i <= 48; i++) {
            double a = -M_PI / 2 + (2 * M_PI + 0.2) * i / 48;
            pts[2 * i] = (int)lround(150 + 30 * cos(a));
            pts[2 * i + 1] = (int)lround(60 + 44 * sin(a));
        }
        stroke(pts, 49);
        break;
    }
    case '+':
        stroke((const int[]){ 105, 60, 195, 62 }, 2);
        stroke((const int[]){ 150, 18, 148, 104 }, 2);
        break;
    case '-': stroke((const int[]){ 100, 58, 140, 60, 190, 59 }, 3); break;
    case '*':
        stroke((const int[]){ 115, 25, 185, 95 }, 2);
        stroke((const int[]){ 183, 27, 117, 97 }, 2);
        break;
    case '/':
        stroke((const int[]){ 105, 60, 195, 60 }, 2);
        stroke((const int[]){ 150, 30, 151, 31 }, 2);
        stroke((const int[]){ 150, 90, 151, 91 }, 2);
        break;
    case '=':
        stroke((const int[]){ 105, 45, 195, 46 }, 2);
        stroke((const int[]){ 107, 78, 193, 77 }, 2);
        break;
    default:
        break;
    }
}

void sim_write_char(char ch)
{
    sim_write_stroke_only(ch);
    sim_wait(1100);
}
