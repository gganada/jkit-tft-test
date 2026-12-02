/*
 * render_strokes.c - runs the firmware's own stroke -> 28x28 preprocessing on the PC
 * (core/stroke.c + core/preprocess.c), so synthetic training strokes become exactly
 * the images the kit would produce.
 *
 * stdin  : one sample per line; strokes separated by '|', points "x,y" separated by
 *          spaces (canvas pixel coordinates), e.g.  "10,40 60,40 | 35,10 35,70"
 * argv[1]: output file, 784 bytes per input line (all zero if the writing was too small)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "stroke.h"
#include "preprocess.h"

static stroke_buf_t s;
static uint8_t work[PP_WORK_BYTES];
static char line[1 << 16];

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "usage: render_strokes OUTFILE < strokes.txt\n");
        return 2;
    }
    FILE *out = fopen(argv[1], "wb");
    if (!out) {
        perror(argv[1]);
        return 2;
    }
    static const uint8_t zero[PP_PIXELS];
    while (fgets(line, sizeof(line), stdin)) {
        stroke_clear(&s);
        char *p = line;
        while (*p) {
            while (*p == ' ' || *p == '\t') p++;
            if (*p == '|') { stroke_pen_up(&s); p++; continue; }
            if (*p == '\n' || *p == '\r' || *p == 0) break;
            char *end;
            long x = strtol(p, &end, 10);
            if (end == p || *end != ',') { fprintf(stderr, "bad input near '%.20s'\n", p); return 1; }
            p = end + 1;
            long y = strtol(p, &end, 10);
            if (end == p) { fprintf(stderr, "bad input near '%.20s'\n", p); return 1; }
            p = end;
            stroke_add(&s, (int16_t)x, (int16_t)y);
        }
        stroke_pen_up(&s);
        const uint8_t *img = preprocess(&s, work);
        fwrite(img ? img : zero, 1, PP_PIXELS, out);
    }
    return fclose(out) ? 1 : 0;
}
