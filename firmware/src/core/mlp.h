/*
 * mlp.h - int8 inference of the recognizer (784 -> 32 ReLU -> 15)
 *
 * Integer arithmetic follows TFLite's reference FullyConnected kernel
 * (tensorflow/lite/kernels/internal/reference/integer_ops/fully_connected.h,
 * MultiplyByQuantizedMultiplier from tensorflow/lite/kernels/internal/common.h,
 * Apache License 2.0), so the logits equal those of the TFLite interpreter bit
 * for bit (host test 'mlp' checks this against vectors exported by train.py).
 *
 * Input: the 28x28 image from preprocess(), 0..255 = pixel; the quantized input
 * value is pixel - 128, so (input - zero point) is just the pixel and background
 * pixels contribute nothing: only inked pixels are visited.
 */
#ifndef MLP_H
#define MLP_H

#include <stdint.h>
#include "model_weights.h"

/* hidden may be 0 when not needed */
void mlp_run(const uint8_t *pixels, int8_t logits[MODEL_CLASSES], int8_t *hidden);

/* Softmax over the classes whose bit is set in mask. Returns the best class
 * (0xFF if the mask is empty) and stores its probability in *permille (0..1000),
 * computed with integers from a Q15 exp table generated with the model. */
uint8_t mlp_classify(const int8_t logits[MODEL_CLASSES], uint16_t mask, uint16_t *permille);

/* Runs the reference vectors built into the firmware (core/model_selftest.c) and
 * returns how many give different logits than the TFLite reference (0 = pass).
 * work: at least MODEL_INPUTS bytes of scratch RAM. */
uint8_t mlp_selftest(uint8_t *work);

/* exposed for unit tests */
int32_t mlp_multiply_by_quantized_multiplier(int32_t x, int32_t multiplier, int8_t shift);

#endif
