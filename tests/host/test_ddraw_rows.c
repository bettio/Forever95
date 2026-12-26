/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Rows kept in step between a surface and its DC's section: rows that differ
 * copied, whatever the two pitches, the bytes past a row left alone, and a
 * pixel GDI gave another index of the same colour left with its own.
 */

#include "host_test.h"

#include "ddraw_rows.h"

#include <string.h>

static void test_changed(void)
{
    uint32_t to_words[6];
    uint8_t *to = (uint8_t *) to_words;
    uint8_t from[3 * 7];

    memset(to, 0xEE, sizeof(to_words));
    for (uint32_t index = 0; index < sizeof(from); index++) {
        from[index] = (uint8_t) index;
    }
    ddraw_rows_changed(to, 8, from, 7, 5, 3);
    host_expect("the first row", memcmp(to, from, 5) == 0);
    host_expect("the last row", memcmp(to + 16, from + 14, 5) == 0);
    host_expect("nothing past a row", to[5] == 0xEE && to[7] == 0xEE && to[21] == 0xEE);
    from[7 + 4] = 0x99;
    ddraw_rows_changed(to, 8, from, 7, 5, 3);
    host_expect_u32("a row's last byte alone", to[8 + 4], 0x99);
}

static void test_drawn(void)
{
    static uint32_t colours[256];
    uint8_t to[8] = {1, 2, 3, 4, 5, 6, 7, 0xEE};
    uint8_t from[8] = {1, 9, 3, 8, 5, 6, 0, 0x11};

    for (uint32_t index = 0; index < 256; index++) {
        colours[index] = index * 0x010101U;
    }
    colours[9] = colours[2];
    ddraw_rows_drawn(to, 8, from, 8, 7, 1, colours);
    host_expect_u32("the same colour keeps its index", to[1], 2);
    host_expect_u32("another colour is drawn", to[3], 8);
    host_expect_u32("and the last pixel", to[6], 0);
    host_expect_u32("nothing past the row", to[7], 0xEE);
}

void test_ddraw_rows(void)
{
    test_changed();
    test_drawn();
}
