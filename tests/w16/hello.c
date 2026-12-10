/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* A 16-bit "Hello, world!" box: what its OK answers, and 16. */
#include "kit.h"

const char w16_name[] = "W16HELLO";

int w16_main(void)
{
    int answer = MessageBox(NULL, "Hello, world!", "W16HELLO", MB_OK);

    w16_line("box");
    w16_dec("answer", answer);
    w16_flush();
    return 16;
}
