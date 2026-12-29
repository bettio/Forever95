/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* The x86 engines' own runner: one suite by its name, with the file it reads, or all of them. */
#include <stdio.h>
#include <string.h>

#include "engine_test.h"
#include "host_test.h"

typedef struct
{
    const char *name;
    void (*run)(void);
} Suite;

static const char *suite_file = NULL;

static void run_recorded(void)
{
    test_engine_recorded(suite_file);
}

static const Suite suites[] = {
    {"tiny386", test_engine_tiny386},
    {"recorded", run_recorded},
};

#define SUITES_LEN (sizeof(suites) / sizeof(suites[0]))

int main(int argc, char **argv)
{
    size_t found = 0;

    suite_file = argc > 2 ? argv[2] : NULL;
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
