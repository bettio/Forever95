/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The vandal maps the region read-only and writes to it anyway: the write
 * faults, and only the vandal ends.
 */

#include <stdint.h>

#include "microkit.h"

uintptr_t shared_at;

void init(void)
{
    *(volatile uint32_t *) shared_at = 0xDEADBEEFU;
    microkit_dbg_puts("wrote through a read-only map\n");
}

void notified(microkit_channel ch)
{
    (void) ch;
}
