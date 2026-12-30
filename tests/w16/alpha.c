/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * IsCharAlpha for every character, 16 a line, one bit each, the first one's
 * the highest.
 */
#include "kit.h"

const char w16_name[] = "W16ALPHA";

int w16_main(void)
{
    int row;

    for (row = 0; row < 16; row++) {
        WORD letters = 0;
        int column;

        for (column = 0; column < 16; column++) {
            letters = (WORD) (letters << 1 | (IsCharAlpha((char) (row * 16 + column)) != 0));
        }
        w16_line("row");
        w16_hex("from", row * 16, 2);
        w16_hex("alpha", letters, 4);
        w16_flush();
    }
    w16_line("end");
    w16_dec("one", IsCharAlpha('a') != 0);
    w16_flush();

    return 0;
}
