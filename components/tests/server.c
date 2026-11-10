/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A server answering protected calls: label 7 and three registers in, label
 * 8 and three out. The first is read and written 64 bits wide, through sDDF's
 * layer; the second and third through Microkit's 32-bit word, which cuts the
 * third's high half on its way back. Each answer also takes a deferred
 * notification to its caller, which goes out with the reply. A call it does
 * not expect is answered with label 0.
 */

#include <stdint.h>

#include "microkit.h"
#include "os/sddf.h"

#define LABEL_CALL 7
#define LABEL_REPLY 8
#define REGISTERS 3
#define KICK 3

static int kick_called;

void init(void)
{
}

/* Kick's notification and call wait together; which came first is said here. */
void notified(microkit_channel ch)
{
    if (ch == KICK) {
        microkit_dbg_puts(kick_called ? "kick's call came before its notification\n"
                                      : "kick's notification came before its call\n");
    }
}

microkit_msginfo protected(microkit_channel ch, microkit_msginfo msginfo)
{
    if (ch == KICK) {
        kick_called = 1;
        return microkit_msginfo_new(0, 0);
    }
    if (microkit_msginfo_get_label(msginfo) != LABEL_CALL ||
        microkit_msginfo_get_count(msginfo) != REGISTERS) {
        return microkit_msginfo_new(0, 0);
    }

    uint64_t first = sddf_get_mr(0);
    seL4_Word second = microkit_mr_get(1);
    seL4_Word third = microkit_mr_get(2);

    sddf_set_mr(0, first * 2);
    microkit_mr_set(1, second + 1);
    microkit_mr_set(2, third);
    microkit_deferred_notify(ch);

    return microkit_msginfo_new(LABEL_REPLY, REGISTERS);
}
