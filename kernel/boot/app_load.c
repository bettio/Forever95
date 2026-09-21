/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "app_load.h"

#include "libk.h"

/* The Win32 allocation granularity, which every image base keeps to. */
#define IMAGE_ALIGNMENT 0x10000U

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

pe_error_t app_load_image(PhysAllocator *allocator, PhysRange file, pe_resolver_t resolver,
                          void *context, LoadedImage *out, PeImportSummary *imports)
{
    if (file.size == 0) {
        return PeTruncated;
    }

    LoadedImage loaded;
    memset(&loaded, 0, sizeof(loaded));
    loaded.file = file;

    pe_error_t error = pe_validate((const uint8_t *) (uintptr_t) file.base, file.size,
                                   PeImageExecutable, &loaded.headers);
    if (error != PeOk) {
        return error;
    }

    /*
     * The file is a boot object, which the physical allocator holds for as
     * long as the kernel runs, so it cannot be in the image's way and nothing
     * placed here can land on it (ADR-048).
     */
    error = place_image(allocator, &loaded.headers, &loaded.image);
    if (error != PeOk) {
        return error;
    }

    error = build_image(&loaded.headers, file, loaded.image);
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
    phys_release_range(allocator, loaded.image);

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

    /* The file is a boot object, so it cannot be in the image's way (ADR-048). */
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
