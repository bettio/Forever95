/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A call over a channel that only notifies. Through Microkit's call it is
 * said and goes no further; straight through the gate, the kernel refuses
 * it and ends the component, so what it would say after never comes.
 */

#include "forever95/component_abi.h"
#include "microkit.h"

#define NOTIFY_ONLY 0

void init(void)
{
    unsigned int id = COMPONENT_CALL_PPCALL;
    unsigned int channel = NOTIFY_ONLY;
    unsigned int msginfo = 0;

    microkit_ppcall(NOTIFY_ONLY, microkit_msginfo_new(1, 0));
    __asm__ __volatile__("int $0x30" : "+a"(id), "+c"(channel), "+d"(msginfo) : : "memory");
    microkit_dbg_puts("the kernel let the call through\n");
}

void notified(microkit_channel ch)
{
    (void) ch;
}
