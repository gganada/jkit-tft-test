/*
 * calib.h - touch calibration: three targets solve the affine map, a fourth
 * target far from them checks it. The result is stored in the EEPROM.
 */
#ifndef CALIB_H
#define CALIB_H

#include <stdint.h>

#define CALIB_STEPS     4
#define CALIB_MAX_ERROR 10      /* px allowed at the check target */

uint8_t calib_load(void);       /* 1 if a valid calibration was loaded into pen */
void    calib_run(void);        /* interactive; loops until a calibration passes the check */

void calib_draw(uint8_t step);  /* screen for target 'step' (also used by the PC simulator) */

/* UART log: touch plate wiring check (touch_probe) and the last raw sample */
void calib_log_touch(const char *tag);

#endif
