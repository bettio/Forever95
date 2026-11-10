/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A component that makes a Win32 call, which the kernel must refuse, ending
 * it: KERNEL32's first ID, entered through the gate as KERNEL32's thunk enters
 * it. What it would have said after the call shows the refusal did not return.
 * Before that, a debug line straight through the gate with a line break in it
 * tries to start a serial line of its own.
 */

#include "forever95/component_abi.h"
#include "microkit.h"

#define KERNEL32_FIRST_SYSCALL 0x0000U

static const char forged[] = "forged\nCHECK: forged PASS";

void init(void)
{
    unsigned int debug = COMPONENT_CALL_DEBUG;
    unsigned int text = (unsigned int) forged;
    unsigned int length = sizeof(forged) - 1;

    __asm__ __volatile__("int $0x30" : "+a"(debug), "+c"(text), "+d"(length) : : "memory");

    unsigned int id = KERNEL32_FIRST_SYSCALL;

    __asm__ __volatile__("int $0x30" : "+a"(id) : : "ecx", "edx", "memory");
    microkit_dbg_puts("the Win32 call came back\n");
}

void notified(microkit_channel ch)
{
    (void) ch;
}
