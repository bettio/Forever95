/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * MulDiv against every case Windows 95 answered in Q42SYS's trace,
 * w95tests/REF/OSR2/RESULTS/AUTO/Q42SYS.TXT, read here as it stands: halves
 * rounded away from zero, signs, an overflow and a zero divisor.
 */

#include "host_test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "muldiv.h"

#define STRINGIFY_VALUE(x) #x
#define STRINGIFY(x) STRINGIFY_VALUE(x)
#define TRACE_PATH STRINGIFY(FOREVER95_W95T_RESULTS) "/Q42SYS.TXT"

void test_muldiv(void)
{
    FILE *file = fopen(TRACE_PATH, "rb");
    char line[256];
    uint32_t cases = 0;

    host_expect("Q42SYS's trace opens", file != NULL);
    if (file == NULL) {
        return;
    }
    while (fgets(line, sizeof(line), file) != NULL) {
        long number;
        long numerator;
        long denominator;
        long answer;
        char label[96];

        if (sscanf(line, "Q42SYS|muldiv|a=%ld|b=%ld|c=%ld|r=%ld", &number, &numerator, &denominator,
                   &answer) != 4) {
            continue;
        }
        snprintf(label, sizeof(label), "MulDiv(%ld, %ld, %ld)", number, numerator, denominator);
        host_expect_u32(
            label, (uint32_t) muldiv((int32_t) number, (int32_t) numerator, (int32_t) denominator),
            (uint32_t) answer);
        cases++;
    }
    fclose(file);
    host_expect_u32("every case Q42SYS measured", cases, 14);

    /*
     * Q53GAME's answers (the fourth guest run, which cut that probe's other
     * lines, so its trace is not in REF yet): -2^31 is refused, though it
     * would fit, and so is its opposite.
     */
    host_expect_u32("the most negative quotient is refused",
                    (uint32_t) muldiv(-2147483647 - 1, 1, 1), 0xFFFFFFFFU);
    host_expect_u32("its opposite too", (uint32_t) muldiv(-2147483647 - 1, 1, -1), 0xFFFFFFFFU);
    host_expect_u32("-0x7FFFFFFF fits", (uint32_t) muldiv(2147483647, -1, 1), 0x80000001U);
}
