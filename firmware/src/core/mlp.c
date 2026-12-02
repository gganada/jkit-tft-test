#include "mlp.h"
#include "model_selftest.h"
#include "compat.h"

/* gemmlowp SaturatingRoundingDoublingHighMul: (a*b + nudge) / 2^31, truncated
 * toward zero as in C. Written without 64-bit shifts (the AVR library does those
 * bit by bit): floor(t / 2^31) is bits 31..62 of t, plus one for negative t that
 * is not a multiple of 2^31. |t| < 2^62 except for INT32_MIN^2, handled first. */
static int32_t srdhm(int32_t a, int32_t b)
{
    if (a == b && a == INT32_MIN) return INT32_MAX;
    int64_t ab = (int64_t)a * (int64_t)b;
    int64_t t = ab + (ab >= 0 ? (int64_t)(1L << 30) : (int64_t)(1L - (1L << 30)));
    uint32_t lo = (uint32_t)t, hi = (uint32_t)((uint64_t)t >> 32);
    int32_t q = (int32_t)((hi << 1) | (lo >> 31));
    if ((int32_t)hi < 0 && (lo & 0x7FFFFFFFUL)) q++;
    return q;
}

/* gemmlowp RoundingDivideByPOT */
static int32_t rdbpot(int32_t x, uint8_t exponent)
{
    int32_t mask = (int32_t)(((uint32_t)1 << exponent) - 1);
    int32_t remainder = x & mask;
    int32_t threshold = (mask >> 1) + ((x < 0) ? 1 : 0);
    return (x >> exponent) + ((remainder > threshold) ? 1 : 0);
}

int32_t mlp_multiply_by_quantized_multiplier(int32_t x, int32_t multiplier, int8_t shift)
{
    uint8_t left = shift > 0 ? (uint8_t)shift : 0;
    uint8_t right = shift > 0 ? 0 : (uint8_t)(-shift);
    return rdbpot(srdhm((int32_t)((uint32_t)x << left), multiplier), right);
}

static int8_t requantize(int32_t acc, int32_t mult, int8_t shift, int16_t zp, int16_t lo, int16_t hi)
{
    int32_t v = mlp_multiply_by_quantized_multiplier(acc, mult, shift) + zp;
    if (v < lo) v = lo;
    if (v > hi) v = hi;
    return (int8_t)v;
}

/* Layer 1: the inked pixels are gathered in chunks of {offset of their weight
 * row (LE), value}; then four outputs at a time are accumulated over the chunk.
 * On the AVR that inner loop is hal/mlp_mac4.S (accumulators kept in registers);
 * elsewhere the C reference below. Integer sums are exact, so the order of the
 * additions does not change the result. */
#define CHUNK 64

#ifdef __AVR__
void mlp_mac4(int32_t acc[4], const int8_t *wbase, const uint8_t *list, uint8_t n);
#else
static void mlp_mac4(int32_t acc[4], const int8_t *wbase, const uint8_t *list, uint8_t n)
{
    for (uint8_t k = 0; k < n; k++, list += 3) {
        const int8_t *w = wbase + (list[0] | (list[1] << 8));
        uint8_t px = list[2];
        for (uint8_t j = 0; j < 4; j++) acc[j] += (int16_t)((int8_t)pgm_read_byte(w + j) * (int16_t)px);
    }
}
#endif

/* phase markers for tools/bench (cycle counts on the emulator), compiled out otherwise */
#ifdef MLP_BENCH_MARK
#include <avr/io.h>
#define BENCH_MARK(v) (PORTA = (v))
#else
#define BENCH_MARK(v) ((void)0)
#endif

static void layer1(const uint8_t *pixels, int32_t acc[MODEL_HIDDEN])
{
    uint8_t list[CHUNK * 3];
    for (uint8_t c = 0; c < MODEL_HIDDEN; c++) acc[c] = (int32_t)pgm_read_dword(&model_b1[c]);

    uint16_t i = 0, off = 0;
    while (i < MODEL_INPUTS) {
        uint8_t n = 0, *e = list;
        for (; i < MODEL_INPUTS && n < CHUNK; i++, off += MODEL_HIDDEN) {
            uint8_t px = pixels[i];
            if (px) {
                e[0] = (uint8_t)off;
                e[1] = (uint8_t)(off >> 8);
                e[2] = px;
                e += 3;
                n++;
            }
        }
        for (uint8_t c = 0; c < MODEL_HIDDEN; c += 4)
            mlp_mac4(&acc[c], model_w1 + c, list, n);
    }
}

void mlp_run(const uint8_t *pixels, int8_t logits[MODEL_CLASSES], int8_t *hidden)
{
    int32_t acc[MODEL_HIDDEN];
    int8_t h[MODEL_HIDDEN];

    /* layer 1: acc[c] = bias[c] + sum_i w[i][c] * pixel[i] */
    BENCH_MARK(0x80);
    layer1(pixels, acc);
    BENCH_MARK(0x81);
    for (uint8_t c = 0; c < MODEL_HIDDEN; c++)
        h[c] = requantize(acc[c], (int32_t)pgm_read_dword(&model_m1[c]), (int8_t)pgm_read_byte(&model_s1[c]),
                          MODEL_H_ZP, MODEL_H_MIN, MODEL_H_MAX);

    BENCH_MARK(0x82);
    /* layer 2: logits[k] = bias[k] + sum_c w2[k][c] * (h[c] - h_zp) */
    for (uint8_t k = 0; k < MODEL_CLASSES; k++) {
        int32_t a = (int32_t)pgm_read_dword(&model_b2[k]);
        const int8_t *w2 = model_w2 + (uint16_t)k * MODEL_HIDDEN;
        for (uint8_t c = 0; c < MODEL_HIDDEN; c++)
            a += (int16_t)((int8_t)pgm_read_byte(w2 + c) * (int16_t)(h[c] - MODEL_H_ZP));
        logits[k] = requantize(a, (int32_t)pgm_read_dword(&model_m2[k]), (int8_t)pgm_read_byte(&model_s2[k]),
                               MODEL_OUT_ZP, -128, 127);
    }
    BENCH_MARK(0x83);
    if (hidden)
        for (uint8_t c = 0; c < MODEL_HIDDEN; c++) hidden[c] = h[c];
}

uint8_t mlp_classify(const int8_t logits[MODEL_CLASSES], uint16_t mask, uint16_t *permille)
{
    uint8_t best = 0xFF;
    for (uint8_t k = 0; k < MODEL_CLASSES; k++)
        if ((mask >> k) & 1)
            if (best == 0xFF || logits[k] > logits[best]) best = k;
    if (best == 0xFF) { *permille = 0; return best; }

    /* softmax with exp(-d * output scale) from a Q15 table, d = best - logit
       (same integer computation as tools/model/train.py, which picks the threshold) */
    uint32_t sum = 0;
    for (uint8_t k = 0; k < MODEL_CLASSES; k++) {
        if (!((mask >> k) & 1)) continue;
        uint8_t d = (uint8_t)(logits[best] - logits[k]);
        if (d < MODEL_EXP_LEN) sum += pgm_read_word(&model_exp_q15[d]);
    }
    *permille = (uint16_t)((32768UL * 1000 + sum / 2) / sum);
    return best;
}

uint8_t mlp_selftest(uint8_t *work)
{
    uint8_t bad = 0;
    for (uint8_t n = 0; n < MODEL_SELFTEST_N; n++) {
        int8_t logits[MODEL_CLASSES];
        memcpy_P(work, model_selftest_pixels[n], MODEL_INPUTS);
        mlp_run(work, logits, 0);
        for (uint8_t k = 0; k < MODEL_CLASSES; k++)
            if (logits[k] != (int8_t)pgm_read_byte(&model_selftest_logits[n][k])) {
                bad++;
                break;
            }
    }
    return bad;
}
