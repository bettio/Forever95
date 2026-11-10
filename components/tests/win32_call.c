/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A component that makes a Win32 call, which the kernel must refuse, ending
 * it: KERNEL32's first ID, entered through the gate as KERNEL32's thunk enters
 * it. What it would have said after the call shows the refusal did not return.
 */

#include "microkit.h"

#define KERNEL32_FIRST_SYSCALL 0x0000U

void init(void)
{
    unsigned int id = KERNEL32_FIRST_SYSCALL;

    __asm__ __volatile__("int $0x30" : "+a"(id) : : "ecx", "edx", "memory");
    microkit_dbg_puts("the Win32 call came back\n");
}

void notified(microkit_channel ch)
{
    (void) ch;
}
