/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Notifications it may not send. Through Microkit's call, a channel it was
 * not given and one whose end may not notify are each said and go no
 * further; straight through the gate, the kernel refuses the second and ends
 * it, so what it would say after never comes.
 */

#include "forever95/component_abi.h"
#include "microkit.h"

#define NOT_GIVEN 5
#define SILENT_END 0

void init(void)
{
    unsigned int id = COMPONENT_CALL_NOTIFY;
    unsigned int channel = SILENT_END;

    microkit_notify(NOT_GIVEN);
    microkit_notify(SILENT_END);
    __asm__ __volatile__("int $0x30" : "+a"(id), "+c"(channel) : : "edx", "memory");
    microkit_dbg_puts("the kernel let the notification through\n");
}

void notified(microkit_channel ch)
{
    (void) ch;
}
