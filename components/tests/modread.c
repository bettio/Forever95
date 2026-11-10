/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Reads the module the test boots beside it (ADR-178), named here in
 * another case than the boot gives it: its size, its first bytes, a read
 * running past its end, reads starting at and past its end, and a module the
 * boot does not hold. Last it asks for bytes into memory it does not have,
 * which ends it.
 */

#include <stdint.h>

#include "forever95/module.h"
#include "microkit.h"
#include "test_print.h"

#define MODULE "modread.txt"
#define UNMAPPED ((void *) 0x10000000)

static char bytes[64];

static void say(const char *what, uint32_t count)
{
    microkit_dbg_puts(what);
    if (count == FOREVER95_NO_MODULE) {
        microkit_dbg_puts(" none");
    } else {
        microkit_dbg_puts(" ");
        test_print_number(count);
    }
}

static void say_bytes(uint32_t count)
{
    microkit_dbg_puts(" [");
    for (uint32_t i = 0; i < count; i++) {
        microkit_dbg_putc(bytes[i]);
    }
    microkit_dbg_puts("]\n");
}

void init(void)
{
    uint32_t size = forever95_module_size(MODULE);

    say("size", size);
    microkit_dbg_puts("\n");

    uint32_t count = forever95_module_read(MODULE, 0, bytes, 7);

    say("first", count);
    say_bytes(count);

    count = forever95_module_read(MODULE, size - 5, bytes, sizeof(bytes));
    say("last", count);
    say_bytes(count);

    say("at_end", forever95_module_read(MODULE, size, bytes, sizeof(bytes)));
    say(" past_end", forever95_module_read(MODULE, size + 100, bytes, sizeof(bytes)));
    say(" missing", forever95_module_size("NOSUCH.BIN"));
    microkit_dbg_puts("\n");

    forever95_module_read(MODULE, 0, UNMAPPED, 8);
    microkit_dbg_puts("still here\n");
}

void notified(microkit_channel ch)
{
    (void) ch;
}
