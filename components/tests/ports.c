/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A component given the primary ATA channel's ports (ADR-193): it reads the
 * status register through Microkit's call, with the id and first port its
 * list wrote into it, and an id it was not given is refused by the call.
 */

#include "microkit.h"
#include "test_print.h"

/* Written by the start list from its ioport's setvars. */
uintptr_t ports_id;
uintptr_t ports_base;

void init(void)
{
    (void) microkit_x86_ioport_read_8((microkit_ioport) ports_id, ports_base + 7);
    microkit_dbg_puts("read the status, id ");
    test_print_number((uint32_t) ports_id);
    microkit_dbg_puts(" at ");
    test_print_number((uint32_t) ports_base);
    microkit_dbg_puts("\n");
    (void) microkit_x86_ioport_read_8(5, ports_base + 7);
}

void notified(microkit_channel ch)
{
    (void) ch;
}
