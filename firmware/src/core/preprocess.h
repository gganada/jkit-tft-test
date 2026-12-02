/*
 * preprocess.h - strokes -> 28x28 grayscale image in the MNIST format
 *
 *  1. bounding box of the written points (the drawn area only)
 *  2. scale it, keeping the aspect ratio, so that the ink fits a 20x20 box;
 *     strokes are drawn with a round pen on an 80x80 bit grid (4x supersampling)
 *     and every 4x4 block becomes one gray level (anti-aliasing as in MNIST)
 *  3. move the 20x20 image inside 28x28 so that its center of mass is at the
 *     center of the field
 *
 * Output pixels: 0 = background ... 255 = ink.
 * Memory: one PP_WORK_BYTES buffer is reused by the steps; the result is
 * written to the start of that buffer.
 */
#ifndef PREPROCESS_H
#define PREPROCESS_H

#include <stdint.h>
#include "stroke.h"

#define PP_SIZE        28
#define PP_PIXELS      (PP_SIZE * PP_SIZE)              /* 784 */
#define PP_BOX         20
#define PP_SS          4
#define PP_GRID        (PP_BOX * PP_SS)                 /* 80 */
#define PP_GRID_BYTES  (PP_GRID * PP_GRID / 8)          /* 800 */
#define PP_WORK_BYTES  (PP_GRID_BYTES + PP_BOX * PP_BOX) /* 1200 */

/* pen radius on the 80x80 grid, chosen so the stroke width matches MNIST:
 * median width 2.66 px at radius 4 vs 2.81 px for MNIST (3.10 px at radius 5);
 * measured by tools/model (datasets.stroke_width), see MODEL_REPORT.md */
#define PP_PEN_RADIUS  4

/* writing smaller than this (canvas px, longer side) is ignored (a tap) */
#define PP_MIN_EXTENT  4

/* Returns the 784-byte image (inside work) or 0 if there is nothing to recognize. */
uint8_t *preprocess(const stroke_buf_t *s, uint8_t *work);

#endif
