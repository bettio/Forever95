/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The client of the restart test (ADR-184): it calls the server once as it
 * starts, and says what the region it shares with the server held before
 * and what the server answered. Told by the server, it calls it to end it,
 * and waits in that call for good.
 */

#include <stdbool.h>
#include <stdint.h>

#include "microkit.h"
#include "restart.h"
#include "test_print.h"

#define SERVER 0

uintptr_t shared_at;

static void say(const char *what, uint32_t value)
{
    microkit_dbg_puts(what);
    test_print_number(value);
    microkit_dbg_puts("\n");
}

void init(void)
{
    say("found ", ((RestartShared *) shared_at)->served);
    microkit_ppcall(SERVER, microkit_msginfo_new(RESTART_CALL_COUNT, 0));
    say("answered ", (uint32_t) microkit_mr_get(0));
}

void notified(microkit_channel ch)
{
    if (ch == SERVER) {
        microkit_ppcall(SERVER, microkit_msginfo_new(RESTART_CALL_END, 0));
        microkit_dbg_puts("answered by a server that ended\n");
    }
}
