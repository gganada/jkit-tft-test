/*
 * layout.h - screen regions (landscape 320x240), after the proposal's figure 2:
 *
 *   +--------------------------------------------+
 *   | 3 / 10                              [ 홈 ] |  TOP
 *   |          7 × 8 =  [   5   ]                |  PROBLEM line + ANSWER box
 *   | +----------------------------------------+ |
 *   | | 여기에 한 글자씩 쓰기                   | |  PAD (writing area)
 *   | +----------------------------------------+ |
 *   | 방금 인식된 글자: 5      SW1 지우기 · SW2 제출 |  FOOTER
 *   +--------------------------------------------+
 */
#ifndef LAYOUT_H
#define LAYOUT_H

#include "gfx.h"

#define TOP_LABEL     ((rect_t){ 10, 6, 180, 26 })
#define HOME_BUTTON_X 252
#define HOME_BUTTON_Y 5
#define HOME_BUTTON_W 60
#define HOME_BUTTON_H 28

#define PROBLEM_TEXT  ((rect_t){ 10, 40, 182, 48 })
#define ANSWER_BOX    ((rect_t){ 202, 40, 108, 48 })
#define LINE_BOX      ((rect_t){ 10, 40, 300, 48 })      /* calculator expression line */

#define PAD_FRAME     ((rect_t){ 10, 94, 300, 116 })
#define PAD_INNER     ((rect_t){ 11, 95, 298, 114 })

#define FOOTER_LEFT   ((rect_t){ 10, 214, 150, 22 })
#define FOOTER_RIGHT  ((rect_t){ 160, 214, 150, 22 })

#endif
