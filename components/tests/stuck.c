/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A component whose init() calls a server that ends without answering: it
 * waits for good, never ready, though its process runs on.
 */

#include "microkit.h"

#define DOOMED 0

void init(void)
{
    microkit_ppcall(DOOMED, microkit_msginfo_new(1, 0));
    microkit_dbg_puts("the call came back\n");
}

void notified(microkit_channel ch)
{
    (void) ch;
}
