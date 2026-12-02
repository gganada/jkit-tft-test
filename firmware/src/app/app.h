/* app.h - state shared across screens */
#ifndef APP_H
#define APP_H

#include <stdint.h>

typedef struct {
    uint8_t  selftest_bad;      /* model self-test mismatches at boot */
    uint32_t selftest_us;
} app_status_t;

extern app_status_t app_status;

/* labels used by several screens (program memory) */
extern const char lbl_home[];

#endif
