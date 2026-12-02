#include <math.h>
#include "mlp.h"
#include "model_selftest.h"
#include "compat.h"

/* gemmlowp SaturatingRoundingDoublingHighMul */
static int32_t srdhm(int32_t a, int32_t b)
{
    if (a == b && a == INT32_MIN) return INT32_MAX;
    int64_t ab = (int64_t)a * (int64_t)b;
    int32_t nudge = ab >= 0 ? (1L << 30) : (1L - (1L << 30));
    return (int32_t)((ab + nudge) / (1LL << 31));
}

/* gemmlowp RoundingDivideByPOT */
static int32_t rdbpot(int32_t x, uint8_t exponent)
{
    int32_t mask = (int32_t)((1LL << exponent) - 1);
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

void mlp_run(const uint8_t *pixels, int8_t logits[MODEL_CLASSES], int8_t *hidden)
{
    int32_t acc[MODEL_HIDDEN];
    int8_t h[MODEL_HIDDEN];

    /* layer 1: acc[c] = bias[c] + sum_i w[i][c] * pixel[i] */
    for (uint8_t c = 0; c < MODEL_HIDDEN; c++) acc[c] = (int32_t)pgm_read_dword(&model_b1[c]);
    const int8_t *w = model_w1;
    for (uint16_t i = 0; i < MODEL_INPUTS; i++, w += MODEL_HIDDEN) {
        uint8_t px = pixels[i];
        if (!px) continue;
        for (uint8_t c = 0; c < MODEL_HIDDEN; c++)
            acc[c] += (int16_t)((int8_t)pgm_read_byte(w + c) * (int16_t)px);
    }
    for (uint8_t c = 0; c < MODEL_HIDDEN; c++)
        h[c] = requantize(acc[c], (int32_t)pgm_read_dword(&model_m1[c]), (int8_t)pgm_read_byte(&model_s1[c]),
                          MODEL_H_ZP, MODEL_H_MIN, MODEL_H_MAX);

    /* layer 2: logits[k] = bias[k] + sum_c w2[k][c] * (h[c] - h_zp) */
    for (uint8_t k = 0; k < MODEL_CLASSES; k++) {
        int32_t a = (int32_t)pgm_read_dword(&model_b2[k]);
        const int8_t *w2 = model_w2 + (uint16_t)k * MODEL_HIDDEN;
        for (uint8_t c = 0; c < MODEL_HIDDEN; c++)
            a += (int16_t)((int8_t)pgm_read_byte(w2 + c) * (int16_t)(h[c] - MODEL_H_ZP));
        logits[k] = requantize(a, (int32_t)pgm_read_dword(&model_m2[k]), (int8_t)pgm_read_byte(&model_s2[k]),
                               MODEL_OUT_ZP, -128, 127);
    }
    if (hidden)
        for (uint8_t c = 0; c < MODEL_HIDDEN; c++) hidden[c] = h[c];
}

uint8_t mlp_classify(const int8_t logits[MODEL_CLASSES], uint16_t mask, float *prob)
{
    uint8_t best = 0xFF;
    for (uint8_t k = 0; k < MODEL_CLASSES; k++)
        if ((mask >> k) & 1)
            if (best == 0xFF || logits[k] > logits[best]) best = k;
    if (best == 0xFF) { *prob = 0.0f; return best; }

    float sum = 0.0f;
    for (uint8_t k = 0; k < MODEL_CLASSES; k++)
        if ((mask >> k) & 1)
            sum += expf((float)(logits[k] - logits[best]) * MODEL_OUT_SCALE);
    *prob = 1.0f / sum;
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
