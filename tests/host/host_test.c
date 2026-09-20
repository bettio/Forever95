/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <stdio.h>
#include <string.h>
#include <inttypes.h>

static int failures = 0;

void host_expect(const char *what, bool passed)
{
    if (!passed) {
        printf("FAIL %s\n", what);
        failures++;
    }
}

void host_expect_string(const char *what, const char *actual, const char *expected)
{
    if (strcmp(actual, expected) != 0) {
        printf("FAIL %s: got \"%s\", expected \"%s\"\n", what, actual, expected);
        failures++;
    }
}

void host_expect_sign(const char *what, int actual, int expected_sign)
{
    int actual_sign = (actual > 0) - (actual < 0);

    if (actual_sign != expected_sign) {
        printf("FAIL %s: got %d, expected sign %d\n", what, actual, expected_sign);
        failures++;
    }
}

void host_expect_u32(const char *what, uint32_t actual, uint32_t expected)
{
    if (actual != expected) {
        printf("FAIL %s: got 0x%08" PRIX32 ", expected 0x%08" PRIX32 "\n", what, actual, expected);
        failures++;
    }
}

void host_expect_u64(const char *what, uint64_t actual, uint64_t expected)
{
    if (actual != expected) {
        printf("FAIL %s: got %" PRIu64 ", expected %" PRIu64 "\n", what, actual, expected);
        failures++;
    }
}

int host_failures(void)
{
    return failures;
}
