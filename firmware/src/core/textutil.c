#include "textutil.h"

char *text_u16(char *dst, uint16_t v)
{
    char tmp[6];
    uint8_t n = 0;
    do { tmp[n++] = (char)('0' + v % 10); v /= 10; } while (v);
    while (n) *dst++ = tmp[--n];
    *dst = 0;
    return dst;
}
