/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "test_print.h"

#include "microkit.h"

void test_print_number(unsigned int value)
{
    char digits[10];
    unsigned int count = 0;

    do {
        digits[count++] = (char) ('0' + value % 10);
        value /= 10;
    } while (value != 0);

    while (count != 0) {
        microkit_dbg_putc(digits[--count]);
    }
}
