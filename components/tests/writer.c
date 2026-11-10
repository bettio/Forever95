/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The writer maps the shared region read-write, where the start list's
 * setvar_vaddr says, and leaves words in it for the reader. When the reader
 * notifies it, it sets the flag the reader's init() spins on.
 */

#include <stdint.h>

#include "microkit.h"

#define READER 0

/* Where the region is, written by the start list. */
uintptr_t shared_at;

void init(void)
{
    volatile uint32_t *words = (volatile uint32_t *) shared_at;

    words[0] = 0x46393552U;
    words[1023] = 1234;
    words[1024] = 5678;
}

void notified(microkit_channel ch)
{
    volatile uint32_t *words = (volatile uint32_t *) shared_at;

    if (ch == READER) {
        words[2] = 1;
    }
}
