/*
 * recog.h - one handwritten character -> class, with context and confidence
 *
 *   strokes -> preprocess (28x28) -> int8 MLP -> softmax over the classes the
 *   context allows -> accepted if the confidence reaches MODEL_MIN_PERMILLE,
 *   otherwise "unsure" (shown as '?', the user writes the character again).
 *
 * Context (proposal: 문맥 기반 인식 보정): the problem-mode answer only accepts
 * digits; the calculator accepts only digits at the start of the expression and
 * after an operator (the calculator module computes its mask).
 */
#ifndef RECOG_H
#define RECOG_H

#include <stdint.h>
#include "stroke.h"
#include "model_weights.h"

enum {
    CLS_PLUS = 10,
    CLS_MINUS = 11,
    CLS_TIMES = 12,
    CLS_DIVIDE = 13,
    CLS_EQUALS = 14,
};

#define MASK_DIGITS     0x03FFu
#define MASK_OPERATORS  0x3C00u          /* + - x / */
#define MASK_EQUALS     0x4000u
#define MASK_ALL        0x7FFFu

typedef enum {
    RECOG_NONE = 0,     /* nothing to recognize (tap, tiny scribble, empty mask) */
    RECOG_OK,
    RECOG_UNSURE,       /* best guess below the confidence threshold: ask again */
} recog_status_t;

typedef struct {
    recog_status_t status;
    uint8_t cls;        /* best allowed class (OK and UNSURE) */
    uint8_t prob_pct;   /* its confidence, 0..100 */
} recog_result_t;

recog_status_t recog_strokes(const stroke_buf_t *s, uint8_t *work, uint16_t mask, recog_result_t *r);
recog_status_t recog_image(const uint8_t *img, uint16_t mask, recog_result_t *r);
recog_status_t recog_decide(const int8_t logits[MODEL_CLASSES], uint16_t mask, recog_result_t *r);

const char *recog_text_P(uint8_t cls);  /* UTF-8 text in program memory: "7", "×", ... */
char recog_ascii(uint8_t cls);          /* '0'..'9', '+', '-', '*', '/', '=' */

#endif
