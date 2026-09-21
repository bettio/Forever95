/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "physmap.h"

/*
 * A global rather than a parameter: every layer that touches physical memory
 * needs it, and it changes exactly once, when paging is turned on.
 */
static uintptr_t physmap_offset;

void *phys_to_virt(uint32_t address)
{
    return (void *) (physmap_offset + address);
}

uint32_t virt_to_phys_kernel_direct(const void *pointer)
{
    return (uint32_t) ((uintptr_t) pointer - physmap_offset);
}

void physmap_set_offset(uintptr_t offset)
{
    physmap_offset = offset;
}
