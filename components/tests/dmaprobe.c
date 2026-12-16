/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A component told where its DMA memory is (ADR-381): each region's physical
 * address, which a device would be given, written into it by the start list
 * through Microkit's region_paddr setvar. It writes each address into its
 * region's first word, where the suite finds it to hold it to the frames the
 * kernel took, and says whether the address is one an ISA device reaches,
 * aligned to the power of two that holds the region.
 */

#include <stdint.h>

#include "microkit.h"
#include "test_print.h"

#define ISA_DMA_LIMIT 0x01000000U
#define PAGE_SIZE 0x1000U
#define KIB 1024U

/* Written by the start list from its setvars. */
uintptr_t small_at;
uintptr_t small_size;
uintptr_t small_paddr;
uintptr_t dma_at;
uintptr_t dma_size;
uintptr_t dma_paddr;

static void say_where(uintptr_t at, uintptr_t size, uintptr_t paddr)
{
    uintptr_t alignment = PAGE_SIZE;

    while (alignment < size) {
        alignment <<= 1;
    }
    *(volatile uint32_t *) at = (uint32_t) paddr;

    microkit_dbg_puts("its ");
    test_print_number(size / KIB);
    microkit_dbg_puts(paddr + size <= ISA_DMA_LIMIT ? " KiB region is below 16 MiB"
                                                    : " KiB region is above 16 MiB");
    microkit_dbg_puts(paddr % alignment == 0 ? ", aligned to " : ", not aligned to ");
    test_print_number(alignment / KIB);
    microkit_dbg_puts(" KiB\n");
}

void init(void)
{
    say_where(small_at, small_size, small_paddr);
    say_where(dma_at, dma_size, dma_paddr);
}

void notified(microkit_channel ch)
{
    (void) ch;
}
