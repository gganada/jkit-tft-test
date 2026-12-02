/*
 * writepad.h - the dashed writing area shared by the problem, calculator and
 * data collection screens (one character at a time).
 *
 * The pad owns the stroke buffer and the 1200-byte work buffer used by the
 * preprocessing (and lent to the UART modes for received images).
 */
#ifndef WRITEPAD_H
#define WRITEPAD_H

#include <stdint.h>
#include "canvas.h"
#include "recog.h"

void     wp_draw(void);                         /* frame + hint, empty pad */
void     wp_clear(void);                        /* erase ink and strokes */
uint8_t  wp_pen(const touch_evt_t *e);          /* draws ink; 1 if the event was used */
uint8_t  wp_due(uint32_t now);                  /* 1 once: character finished (1 s pause) */
uint8_t  wp_busy(void);                         /* a stroke is in progress */
uint8_t  wp_has_ink(void);                      /* something written, not yet recognized */
const stroke_buf_t *wp_strokes(void);
uint8_t *wp_work(void);                         /* PP_WORK_BYTES scratch */

/* recognizes the pad's character with the given context mask, then clears the pad;
 * *img receives the 28x28 input (inside wp_work) or 0 */
recog_status_t wp_recognize(uint16_t mask, recog_result_t *r, const uint8_t **img);

#endif
