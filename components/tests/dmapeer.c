/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A second component mapping dmaprobe's region and told its physical address
 * too (ADR-381): it reads what dmaprobe wrote there, the same address.
 */

#include <stdint.h>

#include "microkit.h"

/* Written by the start list from its setvars. */
uintptr_t dma_at;
uintptr_t dma_paddr;

void init(void)
{
    microkit_dbg_puts(*(volatile const uint32_t *) dma_at == (uint32_t) dma_paddr
                          ? "the same physical address as dmaprobe's\n"
                          : "another physical address than dmaprobe's\n");
}

void notified(microkit_channel ch)
{
    (void) ch;
}
