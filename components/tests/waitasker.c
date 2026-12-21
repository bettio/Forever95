/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* The waiter's asker (ADR-572): one protected call, answered once the waiter's waits are done. */

#include "microkit.h"
#include "test_print.h"

#define WAITER 0U

void init(void)
{
    microkit_msginfo answer = microkit_ppcall(WAITER, microkit_msginfo_new(1, 0));

    microkit_dbg_puts("answered ");
    test_print_number((uint32_t) microkit_msginfo_get_label(answer));
    microkit_dbg_puts("\n");
}

void notified(microkit_channel ch)
{
    (void) ch;
}
