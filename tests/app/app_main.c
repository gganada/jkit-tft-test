/*
 * app_main.c - tests of the app/ layer on the PC: the real screen code runs on the
 * simulated LCD/HAL (tests/sim) and is driven with synthetic pen and switch input.
 */
#include <stdio.h>
#include <string.h>
#include "test.h"
#include "app_suites.h"

int t_checks, t_failures;

#define DECLARE(name) void suite_##name(void);
APP_SUITES(DECLARE)

struct suite { const char *name; void (*fn)(void); };
#define ENTRY(name) { #name, suite_##name },
static const struct suite suites[] = { APP_SUITES(ENTRY) };

int main(int argc, char **argv)
{
    int failed_suites = 0;
    for (size_t i = 0; i < sizeof(suites) / sizeof(suites[0]); i++) {
        if (argc > 1 && strcmp(argv[1], suites[i].name) != 0) continue;
        int before = t_failures, checks = t_checks;
        suites[i].fn();
        int f = t_failures - before;
        printf("%-12s %5d checks  %s\n", suites[i].name, t_checks - checks, f ? "FAILED" : "ok");
        if (f) failed_suites++;
    }
    printf("app: %d checks, %d failures\n", t_checks, t_failures);
    return failed_suites ? 1 : 0;
}
