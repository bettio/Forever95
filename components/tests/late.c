/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Late starts after ping has notified it three times on two channels. Its
 * first wait takes both at once, each once: two calls of notified(), the
 * lower channel first.
 */

#include "microkit.h"
#include "test_print.h"

static unsigned int calls;

void init(void)
{
}

void notified(microkit_channel ch)
{
    calls++;
    microkit_dbg_puts("notified on ");
    test_print_number(ch);
    microkit_dbg_puts(", call ");
    test_print_number(calls);
    microkit_dbg_puts("\n");
}
