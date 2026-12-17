/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A component its list gives no BIOS asks for the BIOS's megabyte (ADR-401),
 * and is ended for it.
 */

#include "microkit.h"

#include "forever95/bios_run.h"

void init(void)
{
    (void) forever95_bios_megabyte();
    microkit_dbg_puts("was given the BIOS\n");
}

void notified(microkit_channel ch)
{
    (void) ch;
}
