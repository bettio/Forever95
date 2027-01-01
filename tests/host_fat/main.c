/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * host_fat_runner TEST [ROUNDS [FIRST]]: rounds of a random test over the FAT
 * server on the host, each by its number. A round that fails is told and can be
 * run again alone, ROUNDS 1 and FIRST its number; then the disk is looked at
 * after every step of it.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "random_tests.h"

bool random_explains;

typedef struct
{
    const char *name;
    bool (*round)(uint32_t seed);
    /* As many as the build's tests take the time for; by hand there are to be thousands. */
    uint32_t rounds;
} Test;

static const Test tests[] = {
    {"operations", random_operations, 300},
    {"cut", random_cut, 1000},
    {"copy", random_copy, 1000},
    {"full", random_full, 20},
};

int main(int argc, char **argv)
{
    for (size_t at = 0; argc > 1 && at < sizeof(tests) / sizeof(tests[0]); at++) {
        if (strcmp(argv[1], tests[at].name) != 0) {
            continue;
        }

        uint32_t rounds = argc > 2 ? (uint32_t) strtoul(argv[2], NULL, 10) : tests[at].rounds;
        uint32_t first = argc > 3 ? (uint32_t) strtoul(argv[3], NULL, 10) : 1;
        uint32_t wrong = 0;

        random_explains = rounds == 1;
        for (uint32_t number = 0; number < rounds && wrong < 5; number++) {
            wrong += tests[at].round(first + number) ? 0U : 1U;
        }
        printf("%s: %u rounds from %u, %u wrong\n", tests[at].name, (unsigned int) rounds,
               (unsigned int) first, (unsigned int) wrong);

        return wrong == 0 ? 0 : 1;
    }
    printf("host_fat_runner operations|cut|full [ROUNDS [FIRST]]\n");

    return 2;
}
