/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A component that writes to its own constants, which the kernel loaded
 * read-only: the write faults, and what it would say after never comes.
 */

#include "microkit.h"

static const unsigned int constant = 1;

void init(void)
{
    *(volatile unsigned int *) &constant = 2;
    microkit_dbg_puts("wrote its own constant\n");
}

void notified(microkit_channel ch)
{
    (void) ch;
}
