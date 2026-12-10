/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* USER's entries that need no 16-bit code called back. */

#include "w16_handlers.h"

/* InitApp(hInstance): the task's queue is its thread's, already there (W1: 1). */
cpu_next_t u16_InitApp(W16Host *host, GuestRegs *regs)
{
    (void) host;
    w16_set_ax(regs, 1);

    return CpuGoOn;
}
