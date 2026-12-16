/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * An acknowledgement on a channel that is no interrupt's (ADR-380). Through
 * Microkit's call it is said and goes no further; straight through the gate,
 * the kernel refuses it and ends the component, so what it would say after
 * never comes.
 */

#include "forever95/component_abi.h"
#include "microkit.h"

#define NOTIFY_ONLY 0

void init(void)
{
    unsigned int id = COMPONENT_CALL_IRQ_ACK;
    unsigned int channel = NOTIFY_ONLY;

    microkit_irq_ack(NOTIFY_ONLY);
    __asm__ __volatile__("int $0x30" : "+a"(id), "+c"(channel) : : "edx", "memory");
    microkit_dbg_puts("the kernel let the acknowledgement through\n");
}

void notified(microkit_channel ch)
{
    (void) ch;
}
