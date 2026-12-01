/*
 * sim.h - PC simulator of the LCD (and, later, the other HAL pieces) so that
 * app/ screens can be rendered and checked without the kit.
 */
#ifndef SIM_H
#define SIM_H

#include <stdint.h>
#include "board.h"

extern uint16_t sim_fb[LCD_H][LCD_W];
extern long sim_errors;             /* pushes outside the window, bad windows, ... */

void sim_reset(uint16_t color);
int  sim_write_ppm(const char *path);
uint16_t sim_pixel(int x, int y);

#endif
