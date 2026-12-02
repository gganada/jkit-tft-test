/*
 * bench.c - timing benchmark of the recognition path, built for the ATmega128 with
 * the firmware's own sources and flags, run on tools/bench/avrsim.py (cycle counting).
 *
 * Markers: every write to PORTA records the cycle count (value = marker id).
 * Self-check: the logits of the built-in reference vectors are compared with the
 * TFLite reference; PORTB = 0xAA at the end means every one matched, so the
 * emulator executed the code correctly.
 */
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <math.h>
#include <string.h>
#include "mlp.h"
#include "recog.h"
#include "preprocess.h"
#include "model_selftest.h"

#define MARK(v) do { PORTA = (v); } while (0)

static uint8_t work[PP_WORK_BYTES];
static stroke_buf_t s;

/* points as the kit stores them: 5 ms samples, at least 2 px apart */
static void line(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t steps)
{
    for (uint8_t i = 0; i <= steps; i++)
        stroke_add(&s, (int16_t)(x0 + (int32_t)(x1 - x0) * i / steps), (int16_t)(y0 + (int32_t)(y1 - y0) * i / steps));
}

static void ellipse(int16_t cx, int16_t cy, int16_t rx, int16_t ry, uint8_t steps, float a0, float sweep)
{
    for (uint8_t i = 0; i <= steps; i++) {
        float a = a0 + sweep * i / steps;
        stroke_add(&s, (int16_t)(cx + rx * cosf(a)), (int16_t)(cy + ry * sinf(a)));
    }
}

static uint8_t run_mlp(const uint8_t *img, uint8_t id, int8_t *logits)
{
    MARK(id);
    mlp_run(img, logits, 0);
    MARK(id + 1);
    return 0;
}

int main(void)
{
    DDRA = 0xFF;
    uint8_t bad = 0;
    int8_t logits[MODEL_CLASSES];
    recog_result_t r;

    /* 1. inference on the reference vectors (digits and operators) */
    for (uint8_t n = 0; n < MODEL_SELFTEST_N; n++) {
        memcpy_P(work, model_selftest_pixels[n], MODEL_INPUTS);
        run_mlp(work, (uint8_t)(0x10 + 2 * n), logits);
        for (uint8_t k = 0; k < MODEL_CLASSES; k++)
            if (logits[k] != (int8_t)pgm_read_byte(&model_selftest_logits[n][k])) { bad++; break; }
    }

    /* 2. softmax + decision (integer, Q15 exp table) */
    MARK(0x30);
    recog_decide(logits, MASK_ALL, &r);
    MARK(0x31);

    /* 3. preprocessing + inference of characters written on the canvas */
    /* '1': one short stroke */
    stroke_clear(&s);
    line(150, 12, 152, 104, 46);
    stroke_pen_up(&s);
    MARK(0x40); const uint8_t *img = preprocess(&s, work); MARK(0x41);
    run_mlp(img, 0x42, logits);
    /* '0': one closed loop */
    stroke_clear(&s);
    ellipse(150, 58, 32, 46, 110, -1.57f, 6.5f);
    stroke_pen_up(&s);
    MARK(0x50); img = preprocess(&s, work); MARK(0x51);
    run_mlp(img, 0x52, logits);
    /* '8': two loops, a long stroke (heaviest case) */
    stroke_clear(&s);
    ellipse(150, 32, 24, 24, 90, 1.57f, 6.28f);
    ellipse(150, 82, 30, 26, 110, -1.57f, 6.28f);
    stroke_pen_up(&s);
    MARK(0x60); img = preprocess(&s, work); MARK(0x61);
    run_mlp(img, 0x62, logits);
    /* '=': two strokes */
    stroke_clear(&s);
    line(105, 45, 195, 46, 45);
    stroke_pen_up(&s);
    line(107, 78, 193, 77, 43);
    stroke_pen_up(&s);
    MARK(0x70); img = preprocess(&s, work); MARK(0x71);
    run_mlp(img, 0x72, logits);

    PORTB = bad ? bad : 0xAA;
    MARK(0xFF);
    __asm__ volatile("break");
    for (;;) ;
}
