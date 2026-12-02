/* textutil.h - small string helpers without printf */
#ifndef TEXTUTIL_H
#define TEXTUTIL_H

#include <stdint.h>

/* writes v in decimal plus a terminating NUL; returns a pointer to the NUL */
char *text_u16(char *dst, uint16_t v);

#endif
