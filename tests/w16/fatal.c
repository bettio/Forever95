/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* FatalAppExit: its box, answered with Enter, then the task's end, never a return. */
#include "kit.h"

const char w16_name[] = "W16FATAL";

int w16_main(void)
{
    w16_line("calling");
    w16_flush();
    FatalAppExit(0, "W16FATAL: a fatal error");
    w16_line("returned");
    w16_flush();
    return 1;
}
