/*
 * compat.h - lets core/ code use program-memory tables on the AVR
 * and plain memory when it is compiled on the PC for unit tests.
 */
#ifndef COMPAT_H
#define COMPAT_H

#include <stdint.h>
#include <string.h>

#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define PSTR(s)            (s)
#define pgm_read_byte(p)   (*(const uint8_t *)(p))
#define pgm_read_word(p)   (*(const uint16_t *)(p))
#define pgm_read_dword(p)  (*(const uint32_t *)(p))
#define pgm_read_ptr(p)    (*(void * const *)(p))
#define memcpy_P           memcpy
#define strlen_P           strlen
#define strcpy_P           strcpy
#define strcat_P           strcat
#define snprintf_P         snprintf
#endif

#define ARRAY_LEN(a) (sizeof(a) / sizeof((a)[0]))

#endif
