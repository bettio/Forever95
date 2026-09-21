/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "app_load.h"

#include "libk.h"

/* Enough for the file header and anything that follows it in the copy. */
#define STAGING_ALIGNMENT 16

/* The Win32 allocation granularity, which every image base keeps to. */
#define IMAGE_ALIGNMENT 0x10000U

static PhysRange module_range(const BootModule *module)
{
    PhysRange range;
    range.base = module->start;
    range.size = boot_module_size(module);

    return range;
}

pe_error_t app_reserve_stack(PhysAllocator *allocator, PhysRange *out)
{
    if (phys_allocate_aligned_range(allocator, APP_STACK_SIZE, APP_STACK_ALIGNMENT, out) !=
        PhysOk) {
        return PeOutOfMemory;
    }

    return PeOk;
}

/*
 * The preferred base is always tried first, and an image that cannot be moved
 * is refused exactly as it was before relocation existed (ADR-036). One that
 * can goes wherever there is room, on the same 64 KiB granularity its
 * preferred base had to keep to.
 */
static pe_error_t place_image(PhysAllocator *allocator, const PeHeaders *headers, PhysRange *out)
{
    PhysRange image = {headers->image_base, headers->size_of_image};
    bool usable = phys_is_range_usable(allocator, image);

    if (usable && phys_reserve_range(allocator, image, PhysReserveExclusive) == PhysOk) {
        *out = image;
        return PeOk;
    }

    if (!pe_is_relocatable(headers)) {
        return usable ? PePreferredBaseUnavailable : PeImageNotRam;
    }

    if (phys_allocate_aligned_range(allocator, headers->size_of_image, IMAGE_ALIGNMENT, out) !=
        PhysOk) {
        return PeOutOfMemory;
    }

    return PeOk;
}

/*
 * Before the imports, so the only absolute addresses the image holds when
 * relocation runs are the ones the linker put there. The resolver writes
 * kernel addresses into the IAT, and those must not be moved.
 */
static pe_error_t build_image(const PeHeaders *headers, PhysRange file, PhysRange image)
{
    pe_error_t error = pe_map_image(headers, (const uint8_t *) (uintptr_t) file.base, file.size,
                                    (void *) (uintptr_t) image.base, image.size);
    if (error != PeOk) {
        return error;
    }

    return pe_relocate_image(headers, (void *) (uintptr_t) image.base, image.size, image.base);
}

pe_error_t app_load_image(PhysAllocator *allocator, const BootModule *module,
                          pe_resolver_t resolver, void *context, LoadedImage *out,
                          PeImportSummary *imports)
{
    PhysRange module_bytes = module_range(module);

    if (module_bytes.size == 0) {
        return PeTruncated;
    }

    LoadedImage loaded;
    memset(&loaded, 0, sizeof(loaded));

    /*
     * Validated where the bootloader left it. Nothing is written and every
     * read is bounds checked, so there is nothing to gain by moving it first.
     */
    pe_error_t error = pe_validate((const uint8_t *) (uintptr_t) module_bytes.base,
                                   module_bytes.size, PeImageExecutable, &loaded.headers);
    if (error != PeOk) {
        return error;
    }

    bool module_released = false;
    bool image_reserved = false;
    bool staging_reserved = false;

    /*
     * The module is released before the image range is reserved, and that
     * ordering is the whole trick. If the bootloader placed the module inside
     * the target range, releasing it first makes the reservation succeed and
     * reclaim those bytes; without it, a module in the way and a kernel in the
     * way would be indistinguishable, and only one of them is an error.
     *
     * Releasing does not touch the bytes, and nothing allocates between here
     * and the copy, so the contents stay intact while the range is nominally
     * free.
     */
    phys_error_t phys_error = phys_release_range(allocator, module_bytes);
    if (phys_error != PhysOk && phys_error != PhysNotManaged) {
        return PeOutOfMemory;
    }
    module_released = phys_error == PhysOk;

    error = place_image(allocator, &loaded.headers, &loaded.image);
    if (error != PeOk) {
        goto cleanup;
    }
    image_reserved = true;

    /*
     * Allocating after the image range is reserved is what guarantees the
     * staging copy is not inside it: the range holds no free bytes at all by
     * this point, so the allocator cannot return one.
     */
    if (phys_allocate_aligned_range(allocator, module_bytes.size, STAGING_ALIGNMENT,
                                    &loaded.staging) != PhysOk) {
        error = PeOutOfMemory;
        goto cleanup;
    }
    staging_reserved = true;

    /*
     * memmove rather than memcpy: the module's bytes are free again, so the
     * allocator is entitled to have handed part of them back as staging.
     */
    memmove((void *) (uintptr_t) loaded.staging.base, (const void *) (uintptr_t) module_bytes.base,
            module_bytes.size);

    PhysRange staged = {loaded.staging.base, module_bytes.size};

    error = build_image(&loaded.headers, staged, loaded.image);
    if (error != PeOk) {
        goto cleanup;
    }

    /*
     * Imports are resolved against the mapped image and before the entry point
     * is handed out, inside the same unwind, so a program whose imports cannot
     * be satisfied leaves no reserved range behind and no address a caller
     * could mistake for a runnable one.
     */
    error = pe_resolve_imports(&loaded.headers, (void *) (uintptr_t) loaded.image.base,
                               loaded.image.size, resolver, context, imports);
    if (error != PeOk) {
        goto cleanup;
    }

    loaded.entry_point = loaded.image.base + loaded.headers.address_of_entry_point;

    *out = loaded;

    return PeOk;

cleanup:
    if (staging_reserved) {
        phys_release_range(allocator, loaded.staging);
    }
    if (image_reserved) {
        phys_release_range(allocator, loaded.image);
    }
    /* A failed load must not leave bootloader memory in the free set. */
    if (module_released) {
        phys_reserve_range(allocator, module_bytes, PhysReserveClaim);
    }

    return error;
}

pe_error_t app_map_library(PhysAllocator *allocator, PhysRange file, PeHeaders *headers,
                           PhysRange *image)
{
    pe_error_t error =
        pe_validate((const uint8_t *) (uintptr_t) file.base, file.size, PeImageLibrary, headers);
    if (error != PeOk) {
        return error;
    }

    /* The file is already the kernel's own copy, so it cannot be in the image's way. */
    error = place_image(allocator, headers, image);
    if (error != PeOk) {
        return error;
    }

    error = build_image(headers, file, *image);
    if (error != PeOk) {
        phys_release_range(allocator, *image);
    }

    return error;
}

void app_unmap_library(PhysAllocator *allocator, PhysRange image)
{
    phys_release_range(allocator, image);
}

pe_error_t app_load_input(PhysAllocator *allocator, const BootModule *module, PhysRange *out)
{
    PhysRange module_bytes = module_range(module);
    PhysRange copy = {0, 0};

    if (module_bytes.size == 0) {
        *out = copy;
        return PeOk;
    }

    /* Allocated while the module is still held, so the two cannot overlap. */
    if (phys_allocate_aligned_range(allocator, module_bytes.size, STAGING_ALIGNMENT, &copy) !=
        PhysOk) {
        return PeOutOfMemory;
    }

    memcpy((void *) (uintptr_t) copy.base, (const void *) (uintptr_t) module_bytes.base,
           module_bytes.size);

    phys_error_t phys_error = phys_release_range(allocator, module_bytes);
    if (phys_error != PhysOk && phys_error != PhysNotManaged) {
        phys_release_range(allocator, copy);
        return PeOutOfMemory;
    }

    *out = copy;

    return PeOk;
}
