/*
 * stackmon.h - SRAM use: static data and the deepest stack reached
 *
 * Before main() the free RAM between the end of .bss and the top of the stack
 * is filled with a canary byte (avr-libc FAQ, "stack painting"); the canary
 * bytes still intact later tell how deep the stack has ever grown.
 * The firmware does not use malloc, so that region belongs to the stack only.
 */
#ifndef STACKMON_H
#define STACKMON_H

#include <stdint.h>

uint16_t ram_static_bytes(void);    /* .data + .bss */
uint16_t ram_free_region(void);     /* bytes between .bss and the top of RAM */
uint16_t ram_never_used(void);      /* canary bytes still intact (scan) */

#endif
