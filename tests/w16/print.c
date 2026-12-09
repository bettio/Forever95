/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* The kit itself: one line, and 16 as the task's exit code. */
#include "kit.h"

const char w16_name[] = "W16PRINT";

int w16_main(void)
{
    w16_line("hello");
    w16_dec("n", 1);
    w16_flush();
    return 16;
}
