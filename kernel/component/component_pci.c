/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "component_pci.h"

#include <stddef.h>

#include "libk.h"
#include "pci_config.h"
#include "physmap.h"

typedef struct
{
    PciFunction function;
} PciEntry;

static PciEntry *entries;
static uint32_t entries_len;

typedef struct
{
    uint32_t taken;
    uint32_t capacity;
} Filling;

static void count_function(void *context, const PciFunction *function)
{
    (void) context;
    (void) function;
}

/* A second walk finding more than the first, a device appearing between them, is cut short. */
static void keep_function(void *context, const PciFunction *function)
{
    Filling *filling = context;

    if (filling->taken < filling->capacity) {
        entries[filling->taken++].function = *function;
    }
}

bool component_pci_boot(PhysAllocator *allocator)
{
    entries = NULL;
    entries_len = 0;
    if (!pci_config_present()) {
        return true;
    }

    const PciConfig *config = pci_config_machine();
    uint32_t found = pci_walk(config, count_function, NULL);

    if (found == 0) {
        return true;
    }

    uint32_t size = found * (uint32_t) sizeof(PciEntry);
    PhysRange range;

    if (phys_allocate_aligned_range(allocator, size, PHYS_FRAME_SIZE, &range) != PhysOk) {
        return false;
    }
    entries = phys_to_virt(range.base);
    /* Frames taken at boot hold whatever was there before. */
    memset(entries, 0, size);

    Filling filling = {0, found};

    (void) pci_walk(config, keep_function, &filling);
    entries_len = filling.taken;

    return true;
}

uint32_t component_pci_count(void)
{
    return entries_len;
}

const PciFunction *component_pci_function(uint32_t index)
{
    return index < entries_len ? &entries[index].function : NULL;
}

const PciFunction *component_pci_find(const PciMatch *match)
{
    for (uint32_t i = 0; i < entries_len; i++) {
        if (pci_matches(&entries[i].function, match)) {
            return &entries[i].function;
        }
    }

    return NULL;
}
