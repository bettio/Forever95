/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* The x86 engines' own runner: one suite by its name, with what it takes, or all of them. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#include "engine_test.h"
#include "host_test.h"

typedef struct
{
    const char *name;
    void (*run)(void);
} Suite;

static const char *suite_argument = NULL;

static void run_recorded(void)
{
    test_engine_recorded(suite_argument);
}

static uint32_t examples(void)
{
    return suite_argument != NULL ? (uint32_t) strtoul(suite_argument, NULL, 10) : 0;
}

static void run_native(void)
{
    test_engine_native(examples());
}

static void run_trust(void)
{
    test_engine_trust(examples());
}

static void run_table(void)
{
    test_engine_table(examples());
}

static void run_program(void)
{
    test_engine_program(suite_argument != NULL ? suite_argument : "sums.bin");
}

static const Suite suites[] = {
    {"tiny386", test_engine_tiny386},
    {"interface", test_engine_interface},
    {"real", test_engine_real},
    {"protected", test_engine_protected},
    {"libc", test_engine_libc},
    {"plain", test_engine_plain},
    {"flat", test_engine_flat},
    {"updates", test_engine_updates},
    {"x87", test_engine_x87},
    {"w32host", test_engine_w32host},
    {"recorded", run_recorded},
    {"native", run_native},
    {"trust", run_trust},
    {"table", run_table},
    {"program", run_program},
};

#define SUITES_LEN (sizeof(suites) / sizeof(suites[0]))

int main(int argc, char **argv)
{
    size_t found = 0;

    suite_argument = argc > 2 ? argv[2] : NULL;
    for (size_t at = 0; at < SUITES_LEN; at++) {
        if (argc < 2 || strcmp(argv[1], suites[at].name) == 0) {
            suites[at].run();
            found++;
        }
    }
    if (found == 0) {
        printf("unknown suite \"%s\"\n", argv[1]);
        return 1;
    }
    if (host_failures() != 0) {
        printf("%d check(s) failed\n", host_failures());
        return 1;
    }
    printf("all engine checks passed\n");

    return 0;
}
