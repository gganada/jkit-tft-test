/*
 * The firmware kernel must reproduce TFLite's reference int8 kernels exactly:
 * tests/data/model_vectors.bin holds images with the hidden activations and logits
 * computed by the TFLite interpreter (BUILTIN_REF) in tools/model/train.py.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "test.h"
#include "mlp.h"

#define VEC_PATH "tests/data/model_vectors.bin"

static uint16_t rd16(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }

SUITE(mlp)
{
    /* gemmlowp helpers: values from TFLite's own tests and hand calculation */
    CHECK_EQ(mlp_multiply_by_quantized_multiplier(1000, 1 << 30, 0), 500);      /* x * 0.5 */
    CHECK_EQ(mlp_multiply_by_quantized_multiplier(1000, 1 << 30, -1), 250);     /* x * 0.25 */
    CHECK_EQ(mlp_multiply_by_quantized_multiplier(-1000, 1 << 30, -1), -250);
    CHECK_EQ(mlp_multiply_by_quantized_multiplier(3, 1 << 30, -1), 1);          /* 0.75 -> 1 */
    CHECK_EQ(mlp_multiply_by_quantized_multiplier(-3, 1 << 30, -1), -1);
    CHECK_EQ(mlp_multiply_by_quantized_multiplier(1000, 1 << 30, 1), 1000);     /* x * 2 * 0.5 */

    FILE *f = fopen(VEC_PATH, "rb");
    CHECK(f != NULL);
    if (!f) return;
    uint8_t hdr[12];
    CHECK_EQ(fread(hdr, 1, sizeof(hdr), f), sizeof(hdr));
    CHECK(memcmp(hdr, "MVEC", 4) == 0);
    uint16_t n = rd16(hdr + 4), inputs = rd16(hdr + 6), hid = rd16(hdr + 8), classes = rd16(hdr + 10);
    CHECK_EQ(inputs, MODEL_INPUTS);
    CHECK_EQ(hid, MODEL_HIDDEN);
    CHECK_EQ(classes, MODEL_CLASSES);
    CHECK(n >= 100);

    int mismatched = 0, correct = 0, correct_digits = 0, digits = 0;
    double max_pm_err = 0;
    for (uint16_t i = 0; i < n; i++) {
        uint8_t label, px[MODEL_INPUTS];
        int8_t want_h[MODEL_HIDDEN], want_l[MODEL_CLASSES], h[MODEL_HIDDEN], l[MODEL_CLASSES];
        if (fread(&label, 1, 1, f) != 1 || fread(px, 1, sizeof(px), f) != sizeof(px) ||
            fread(want_h, 1, sizeof(want_h), f) != sizeof(want_h) ||
            fread(want_l, 1, sizeof(want_l), f) != sizeof(want_l)) {
            CHECK(0);
            break;
        }
        mlp_run(px, l, h);
        if (memcmp(h, want_h, sizeof(h)) || memcmp(l, want_l, sizeof(l))) {
            if (mismatched < 3) {
                printf("  vector %u differs:", i);
                for (int k = 0; k < MODEL_CLASSES; k++) printf(" %d/%d", l[k], want_l[k]);
                printf("\n");
            }
            mismatched++;
        }
        uint16_t pm;
        uint8_t best = mlp_classify(l, 0x7FFF, &pm);
        correct += best == label;
        CHECK(pm > 0 && pm <= 1000);
        /* the integer softmax (Q15 exp table) agrees with the floating-point one */
        double e = 0;
        for (int k = 0; k < MODEL_CLASSES; k++) e += exp((l[k] - l[best]) * (double)MODEL_OUT_SCALE);
        double want_pm = 1000.0 / e;
        if (fabs(pm - want_pm) > max_pm_err) max_pm_err = fabs(pm - want_pm);
        if (label < 10) {
            digits++;
            correct_digits += mlp_classify(l, 0x03FF, &pm) == label;   /* problem mode: digits only */
        }
    }
    fclose(f);
    CHECK_EQ(mismatched, 0);
    CHECK(max_pm_err <= 1.0);
    /* the vectors are a sample of the test sets; the model must be clearly useful on them */
    CHECK(correct * 100 >= n * 90);
    CHECK(correct_digits * 100 >= digits * 93);
    printf("  %u vectors bit-exact, accuracy %d/%u (digits only %d/%d), integer softmax within %.2f permille\n",
           n - mismatched, correct, n, correct_digits, digits, max_pm_err);

    /* the self-test built into the firmware passes */
    static uint8_t work[MODEL_INPUTS];
    CHECK_EQ(mlp_selftest(work), 0);

    /* masks */
    int8_t lg[MODEL_CLASSES];
    memset(lg, 0, sizeof(lg));
    lg[12] = 100;                       /* strongest: 'x' */
    lg[7] = 50;
    uint16_t pm;
    CHECK_EQ(mlp_classify(lg, 0x7FFF, &pm), 12);
    CHECK_EQ(mlp_classify(lg, 0x03FF, &pm), 7);     /* digits only */
    CHECK_EQ(mlp_classify(lg, 0, &pm), 0xFF);
    CHECK_EQ(mlp_classify(lg, 1u << 3, &pm), 3);    /* single allowed class: probability 1 */
    CHECK_EQ(pm, 1000);
    /* extreme logits: d = 255, all 15 classes equal (smallest confidence) */
    memset(lg, -128, sizeof(lg));
    lg[0] = 127;
    CHECK_EQ(mlp_classify(lg, 0x7FFF, &pm), 0);
    CHECK_EQ(pm, 1000);
    memset(lg, 5, sizeof(lg));
    CHECK_EQ(mlp_classify(lg, 0x7FFF, &pm), 0);     /* first one on ties */
    CHECK_EQ(pm, 67);                               /* 1000 / 15 */
}
