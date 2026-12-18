/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Where the kernel and its modules go. The kernel's segments keep their
 * physical addresses; the modules follow its last segment, each on a page
 * boundary, as the kernel's Multiboot header asks. DOS still lives below
 * and in the first 64 KiB above 1 MiB while F95 reads the files, so every
 * byte is first staged above the whole layout, and moved down in one copy
 * once DOS is no longer needed. Staged above it, nothing is overwritten
 * before it is moved.
 */

#ifndef _F95_LAYOUT_H_
#define _F95_LAYOUT_H_

#include <stdbool.h>
#include <stdint.h>

#include "f95_elf.h"
#include "f95_list.h"

#define F95_LAYOUT_PAGE 0x1000U

/* A BIOS memory map entry (INT 15h E820h), its 64-bit fields in halves. */
typedef struct F95Region
{
    uint32_t base_low;
    uint32_t base_high;
    uint32_t length_low;
    uint32_t length_high;
    uint32_t type;
} F95Region;

#define F95_REGION_AVAILABLE 1U

typedef struct F95Layout
{
    /* The kernel's lowest address, where the staged bytes are copied to. */
    uint32_t base;
    uint32_t kernel_end;
    uint32_t module_start[F95_LIST_MODULES_MAX];
    uint32_t module_end[F95_LIST_MODULES_MAX];
    uint32_t modules_len;
    uint32_t end;
} F95Layout;

/**
 * @brief Place the kernel's segments and the modules
 *
 * @param sizes Each module's size in bytes, in the list's order
 * @return false when the layout would pass the end of the 32-bit space
 */
bool f95_layout_place(const F95Kernel *kernel, const uint32_t *sizes, uint32_t count,
                      F95Layout *out);

/**
 * @brief Where the staging area starts in a free stretch of memory
 *
 * @param free_start The stretch's first byte
 * @param free_end The byte after its last
 * @param staging Where the staged bytes start: page-aligned, at the layout's
 *        end or above it
 * @return Whether the whole layout fits there
 */
bool f95_layout_staging(const F95Layout *layout, uint32_t free_start, uint32_t free_end,
                        uint32_t *staging);

/**
 * @brief Whether the map says every byte of [start, end) is memory to use
 *
 * Adjacent entries count together, as a BIOS may split one stretch of RAM.
 */
bool f95_layout_available(const F95Region *regions, uint32_t count, uint32_t start, uint32_t end);

/* At most this many regions come from a BIOS's sizes alone. */
#define F95_SIZED_REGIONS 3U

/**
 * @brief The memory map a BIOS without INT 15h E820h gives by sizes alone
 *
 * Conventional memory from 0 (INT 12h, in KB), the memory from 1 MB below
 * 16 MB (E801h's first answer, or 88h's, in KB) and the memory from 16 MB
 * (E801h's 64 KB blocks), each available; a size of 0 gives no region.
 *
 * @return how many regions it wrote into @p regions, which holds
 *         F95_SIZED_REGIONS
 */
uint32_t f95_layout_sized_regions(uint32_t conventional_kb, uint32_t below_16m_kb,
                                  uint32_t above_16m_blocks, F95Region *regions);

#endif
