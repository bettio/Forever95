/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A call to an entry the host has not built, KERNEL's SwapRecording, a help
 * for whoever tuned a program for real mode: it ends the task, naming itself.
 */
#include "kit.h"

const char w16_name[] = "W16STUB";

int w16_main(void)
{
    w16_line("calling");
    w16_flush();
    SwapRecording(0);
    w16_line("returned");
    w16_flush();
    return 1;
}
