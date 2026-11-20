/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "boot_objects.h"

#include "libk.h"
#include "physmap.h"

/*
 * Objects are packed at this alignment inside the one allocation. It keeps
 * every object where a structure could be read from it, and nothing depends
 * on more: a PE image is mapped from its object, not run in place.
 */
#define BOOT_OBJECT_ALIGNMENT 16U

#define STORAGE_ALIGNMENT 0x1000U

#define FNV_OFFSET_BASIS 0x811C9DC5U
#define FNV_PRIME 0x01000193U

static uint32_t align_up(uint32_t value, uint32_t alignment)
{
    return (value + alignment - 1) & ~(alignment - 1);
}

static PhysRange module_range(const BootModule *module)
{
    PhysRange range;
    range.base = module->start;
    range.size = boot_module_size(module);

    return range;
}

static bool ranges_overlap(PhysRange a, PhysRange b)
{
    return a.size != 0 && b.size != 0 && a.base < b.base + b.size && b.base < a.base + a.size;
}

boot_objects_error_t boot_objects_build(BootObjectCatalog *catalog, const BootInfo *info,
                                        PhysAllocator *allocator, PhysRange kernel)
{
    memset(catalog, 0, sizeof(*catalog));

    uint32_t total = 0;

    for (size_t i = 0; i < info->modules_len; i++) {
        PhysRange module = module_range(&info->modules[i]);

        if (ranges_overlap(module, kernel)) {
            return BootObjectsKernelOverlap;
        }

        total += align_up(module.size, BOOT_OBJECT_ALIGNMENT);
    }

    if (total != 0 && phys_allocate_aligned_range(allocator, total, STORAGE_ALIGNMENT,
                                                  &catalog->storage) != PhysOk) {
        return BootObjectsNoMemory;
    }

    const BootModule *application = boot_info_find_application(info);
    const BootModule *input = boot_info_find_module(info, BOOT_INPUT_MODULE_NAME);
    uint32_t next = catalog->storage.base;

    for (size_t i = 0; i < info->modules_len; i++) {
        const BootModule *module = &info->modules[i];
        BootObject *object = &catalog->objects[i];
        uint32_t size = boot_module_size(module);

        memcpy(object->name, module->name, sizeof(object->name));
        object->bytes.base = next;
        object->bytes.size = size;

        memcpy(phys_to_virt(next), phys_to_virt(module->start), size);
        object->checksum = boot_objects_checksum(boot_object_data(object), size);

        if (module == application) {
            object->flags |= BOOT_OBJECT_APPLICATION;
        }
        if (module == input) {
            object->flags |= BOOT_OBJECT_INPUT;
        }

        next += align_up(size, BOOT_OBJECT_ALIGNMENT);
    }

    catalog->objects_len = info->modules_len;

    /*
     * Only now, with every byte copied. A module the bootloader happened to put
     * where a program wants to go is then no obstacle to it (ADR-010's
     * argument, moved to boot).
     */
    for (size_t i = 0; i < info->modules_len; i++) {
        PhysRange module = module_range(&info->modules[i]);

        if (module.size != 0) {
            phys_release_range(allocator, module);
        }
    }

    return BootObjectsOk;
}

boot_objects_error_t boot_objects_add_builtin(BootObjectCatalog *catalog, const char *name,
                                              const uint8_t *bytes, uint32_t size,
                                              PhysAllocator *allocator)
{
    BootObject *object = &catalog->builtin;
    PhysRange range;
    size_t length = strlen(name);

    if (length >= sizeof(object->name) ||
        phys_allocate_aligned_range(allocator, align_up(size, BOOT_OBJECT_ALIGNMENT),
                                    STORAGE_ALIGNMENT, &range) != PhysOk) {
        return BootObjectsNoMemory;
    }
    memset(object, 0, sizeof(*object));
    memcpy(object->name, name, length + 1);
    object->bytes.base = range.base;
    object->bytes.size = size;
    memcpy(phys_to_virt(range.base), bytes, size);
    object->checksum = boot_objects_checksum(boot_object_data(object), size);
    catalog->has_builtin = true;

    return BootObjectsOk;
}

const BootObject *boot_objects_find(const BootObjectCatalog *catalog, const char *name)
{
    for (size_t i = 0; i < catalog->objects_len; i++) {
        if (boot_command_names(catalog->objects[i].name, name)) {
            return &catalog->objects[i];
        }
    }

    return NULL;
}

const BootObject *boot_objects_application(const BootObjectCatalog *catalog)
{
    for (size_t i = 0; i < catalog->objects_len; i++) {
        if ((catalog->objects[i].flags & BOOT_OBJECT_APPLICATION) != 0) {
            return &catalog->objects[i];
        }
    }

    return NULL;
}

bool boot_object_file_name(const BootObject *object, char *out, size_t out_size)
{
    return boot_command_file_name(object->name, out, out_size);
}

bool boot_object_arguments(const BootObject *object, char *out, size_t out_size)
{
    return boot_command_arguments(object->name, out, out_size);
}

const uint8_t *boot_object_data(const BootObject *object)
{
    return phys_to_virt(object->bytes.base);
}

uint32_t boot_objects_checksum(const uint8_t *bytes, uint32_t size)
{
    uint32_t hash = FNV_OFFSET_BASIS;

    for (uint32_t i = 0; i < size; i++) {
        hash ^= bytes[i];
        hash *= FNV_PRIME;
    }

    return hash;
}

bool boot_objects_intact(const BootObjectCatalog *catalog)
{
    for (size_t i = 0; i < catalog->objects_len; i++) {
        const BootObject *object = &catalog->objects[i];

        if (boot_objects_checksum(boot_object_data(object), object->bytes.size) !=
            object->checksum) {
            return false;
        }
    }

    return !catalog->has_builtin ||
           boot_objects_checksum(boot_object_data(&catalog->builtin),
                                 catalog->builtin.bytes.size) == catalog->builtin.checksum;
}
