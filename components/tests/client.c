/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A client of the server: one call from init(), another when kick notifies
 * it, each checked register by register. What the server's deferred
 * notification brings after each answer is said too.
 */

#include <stdint.h>

#include "microkit.h"
#include "os/sddf.h"
#include "test_print.h"

#define SERVER 0
#define KICK 1

#define FIRST_SENT 0x0123456789ABCDEFULL
#define FIRST_BACK 0x02468ACF13579BDEULL
#define THIRD_SENT 0x100000005ULL

static unsigned int calls;

static void call(void)
{
    sddf_set_mr(0, FIRST_SENT);
    microkit_mr_set(1, 41);
    sddf_set_mr(2, THIRD_SENT);

    microkit_msginfo reply = microkit_ppcall(SERVER, microkit_msginfo_new(7, 3));
    int right = microkit_msginfo_get_label(reply) == 8 && microkit_msginfo_get_count(reply) == 3 &&
                sddf_get_mr(0) == FIRST_BACK && sddf_get_mr(1) == 42 && sddf_get_mr(2) == 5;

    calls++;
    microkit_dbg_puts("call ");
    test_print_number(calls);
    microkit_dbg_puts(right ? " right\n" : " wrong\n");
}

void init(void)
{
    call();
}

void notified(microkit_channel ch)
{
    if (ch == KICK) {
        call();
    } else if (ch == SERVER) {
        microkit_dbg_puts("notified by the server\n");
    }
}
