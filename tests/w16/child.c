/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* W16EXEC's 16-bit child: it runs until C:\W16\OUT\GO.TXT is there, then ends with 7. */
#include "kit.h"

const char w16_name[] = "W16CHILD";

int w16_main(void)
{
    OFSTRUCT o;
    long tries;

    for (tries = 0; tries < 200000L; tries++) {
        if (OpenFile("C:\\W16\\OUT\\GO.TXT", &o, OF_EXIST) != HFILE_ERROR) {
            return 7;
        }
        Yield();
    }
    return 1;
}
