/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A component given no ports reads the same status register as one that
 * was, run after it (ADR-193): the CPU refuses it, as the map of the
 * component before is not this one's, and it ends.
 */

#include "microkit.h"

void init(void)
{
    uint8_t status;

    __asm__ __volatile__("inb %w1, %b0" : "=a"(status) : "Nd"((uint16_t) 0x1F7));
    microkit_dbg_puts("read a port it was not given\n");
}

void notified(microkit_channel ch)
{
    (void) ch;
}
