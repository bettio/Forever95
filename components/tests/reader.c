/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The reader maps the same region read-only, elsewhere, and reads what the
 * writer left, across the region's two pages. Its init() then notifies the
 * writer, started before it, and spins until the writer's notified() sets a
 * flag: only preemption lets the writer run. Its configuration section comes
 * from the build, as sDDF's do.
 */

#include <stdint.h>

#include "microkit.h"
#include "test_print.h"

#define WRITER 0
#define CONFIG_SIZE 16

uint32_t shared_at;
uint64_t shared_size;
char config[CONFIG_SIZE] __attribute__((section(".test_config")));

void init(void)
{
    const volatile uint32_t *words = (const volatile uint32_t *) (uintptr_t) shared_at;
    int right = words[0] == 0x46393552U && words[1023] == 1234 && words[1024] == 5678;

    microkit_dbg_puts(right ? "read what the writer wrote, " : "read something else, ");
    test_print_number((unsigned int) shared_size);
    microkit_dbg_puts(" bytes\n");
    microkit_dbg_puts(words[3] == 0 ? "a word nobody wrote is zero\n"
                                    : "a word nobody wrote is not zero\n");

    microkit_dbg_puts("config: ");
    for (int i = 0; i < CONFIG_SIZE && config[i] != '\n' && config[i] != '\0'; i++) {
        microkit_dbg_putc(config[i]);
    }
    microkit_dbg_putc('\n');

    microkit_notify(WRITER);
    while (words[2] == 0) {
    }
    microkit_dbg_puts("the writer set the flag\n");
}

void notified(microkit_channel ch)
{
    (void) ch;
}
