/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A component told where its DMA memory is (ADR-381): the region's physical
 * address, which a device would be given, written into it by the start list
 * through Microkit's region_paddr setvar. It writes that address into the
 * region's first word, where the suite finds it to hold it to the frames the
 * kernel took, and says whether the address is one an ISA device reaches.
 */

#include <stdint.h>

#include "microkit.h"

#define ISA_DMA_LIMIT 0x01000000U

/* Written by the start list from its setvars. */
uintptr_t dma_at;
uintptr_t dma_size;
uintptr_t dma_paddr;

void init(void)
{
    *(volatile uint32_t *) dma_at = (uint32_t) dma_paddr;

    int below = dma_paddr + dma_size <= ISA_DMA_LIMIT;
    int aligned = dma_paddr % dma_size == 0;

    microkit_dbg_puts(below ? "its DMA memory is below 16 MiB" : "its DMA memory is above 16 MiB");
    microkit_dbg_puts(aligned ? ", aligned to its size\n" : ", not aligned to its size\n");
}

void notified(microkit_channel ch)
{
    (void) ch;
}
