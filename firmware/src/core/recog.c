#include "recog.h"
#include "preprocess.h"
#include "mlp.h"
#include "compat.h"

static const char texts[MODEL_CLASSES][4] PROGMEM = {
    "0", "1", "2", "3", "4", "5", "6", "7", "8", "9",
    "+", "\xE2\x88\x92", "\xC3\x97", "\xC3\xB7", "=",     /* + − × ÷ = */
};

static const char ascii[MODEL_CLASSES] PROGMEM = {
    '0', '1', '2', '3', '4', '5', '6', '7', '8', '9', '+', '-', '*', '/', '=',
};

const char *recog_text_P(uint8_t cls) { return cls < MODEL_CLASSES ? texts[cls] : PSTR("?"); }

char recog_ascii(uint8_t cls) { return cls < MODEL_CLASSES ? (char)pgm_read_byte(&ascii[cls]) : '?'; }

recog_status_t recog_decide(const int8_t logits[MODEL_CLASSES], uint16_t mask, recog_result_t *r)
{
    float p;
    uint8_t best = mlp_classify(logits, (uint16_t)(mask & MASK_ALL), &p);
    if (best == 0xFF) {
        r->status = RECOG_NONE;
        r->cls = 0xFF;
        r->prob_pct = 0;
        return r->status;
    }
    r->cls = best;
    r->prob_pct = (uint8_t)(p * 100.0f + 0.5f);
    r->status = (p >= MODEL_MIN_PROB) ? RECOG_OK : RECOG_UNSURE;
    return r->status;
}

recog_status_t recog_image(const uint8_t *img, uint16_t mask, recog_result_t *r)
{
    int8_t logits[MODEL_CLASSES];
    mlp_run(img, logits, 0);
    return recog_decide(logits, mask, r);
}

recog_status_t recog_strokes(const stroke_buf_t *s, uint8_t *work, uint16_t mask, recog_result_t *r)
{
    const uint8_t *img = preprocess(s, work);
    if (!img) {
        r->status = RECOG_NONE;
        r->cls = 0xFF;
        r->prob_pct = 0;
        return r->status;
    }
    return recog_image(img, mask, r);
}
