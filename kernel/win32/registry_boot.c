/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "registry.h"

#include "physmap.h"

/*
 * One key or value of the registry a boot starts with. The source tree
 * writes them as REGEDIT4 text (kernel/win32/advapi32/defaults.reg), our
 * own and never copied from a Windows registry, and tools/reg_defaults.py
 * turns that into this table, so no parser of that text runs here.
 */
typedef struct
{
    uint32_t root;
    const char *path;
    const char *name;
    uint32_t type;
    const uint8_t *data;
    uint32_t length;
} RegistryDefault;

#include "registry_defaults.inc"

static Registry machine;
static RegistryScratch *scratch;

static bool take(PhysAllocator *allocator, uint32_t size, void **out)
{
    PhysRange range;

    if (phys_allocate_aligned_range(allocator, size, PHYS_FRAME_SIZE, &range) != PhysOk) {
        return false;
    }

    *out = phys_to_virt(range.base);

    return true;
}

bool registry_boot(PhysAllocator *allocator)
{
    void *keys;
    void *values;
    void *arena;

    if (!take(allocator, REGISTRY_KEY_CAPACITY * sizeof(RegistryKey), &keys) ||
        !take(allocator, REGISTRY_VALUE_CAPACITY * sizeof(RegistryValue), &values) ||
        !take(allocator, REGISTRY_ARENA_SIZE, &arena) ||
        !take(allocator, sizeof(RegistryScratch), (void **) &scratch) ||
        !registry_init(&machine, keys, REGISTRY_KEY_CAPACITY, values, REGISTRY_VALUE_CAPACITY,
                       arena, REGISTRY_ARENA_SIZE)) {
        return false;
    }

    for (size_t i = 0; i < sizeof(registry_defaults) / sizeof(registry_defaults[0]); i++) {
        const RegistryDefault *entry = &registry_defaults[i];
        uint32_t handle;

        if (registry_open(&machine, entry->root, entry->path, true, &handle, NULL) != RegistryOk) {
            return false;
        }

        bool set = entry->name == NULL || registry_set(&machine, handle, entry->name, entry->type,
                                                       entry->data, entry->length) == RegistryOk;

        registry_close(&machine, handle);

        if (!set) {
            return false;
        }
    }

    return true;
}

Registry *registry_machine(void)
{
    return &machine;
}

RegistryScratch *registry_scratch(void)
{
    return scratch;
}
