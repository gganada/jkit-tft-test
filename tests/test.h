/* test.h - minimal unit test helpers for the host build of core/ */
#ifndef TEST_H
#define TEST_H

#include <stdio.h>

extern int t_checks, t_failures;

#define CHECK(cond) do {                                                      \
        t_checks++;                                                           \
        if (!(cond)) {                                                        \
            t_failures++;                                                     \
            printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);          \
        }                                                                     \
    } while (0)

#define CHECK_EQ(a, b) do {                                                   \
        long long _a = (long long)(a), _b = (long long)(b);                   \
        t_checks++;                                                           \
        if (_a != _b) {                                                       \
            t_failures++;                                                     \
            printf("  FAIL %s:%d: %s == %s (%lld != %lld)\n",                 \
                   __FILE__, __LINE__, #a, #b, _a, _b);                       \
        }                                                                     \
    } while (0)

#define CHECK_NEAR(a, b, tol) do {                                            \
        double _a = (double)(a), _b = (double)(b), _t = (double)(tol);        \
        t_checks++;                                                           \
        if (!(_a - _b <= _t && _b - _a <= _t)) {                              \
            t_failures++;                                                     \
            printf("  FAIL %s:%d: %s ~= %s (%g vs %g, tol %g)\n",             \
                   __FILE__, __LINE__, #a, #b, _a, _b, _t);                   \
        }                                                                     \
    } while (0)

/* every suite is listed once in tests/suites.h */
#define SUITE(name) void suite_##name(void)

#endif
