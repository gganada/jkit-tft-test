/* board_init.h - first thing main() calls */
#ifndef BOARD_INIT_H
#define BOARD_INIT_H

/* Disables JTAG (frees PF4..PF7) and turns the FND off.
 * Leaves every shield pin (PORTC, PF1..PF4, PG4) untouched = Hi-Z. */
void board_init_early(void);

#endif
