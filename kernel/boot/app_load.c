/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "app_load.h"

#include "abi.h"
#include "libk.h"
#include "paging.h"
#include "physmap.h"

/* The Win32 allocation granularity, which every image base keeps to. */
#define IMAGE_ALIGNMENT 0x10000U

/*
 * Committed whole, since nothing grows it on demand: there is no guard page
 * and no demand paging (ADR-054).
 */
pe_error_t app_reserve_stack(AddressSpace *space, PhysRange *out)
{
    uint32_t base;

    if (address_space_reserve(space, 0, APP_STACK_SIZE, RegionReservation, PAGE_READWRITE, &base) !=
        RegionsOk) {
        return PeOutOfMemory;
    }

    if (address_space_commit(space, base, APP_STACK_SIZE, PAGE_READWRITE,
                             VmPageWritable | VmPageUser) != RegionsOk) {
        address_space_release(space, base);
        return PeOutOfMemory;
    }

    out->base = base;
    out->size = APP_STACK_SIZE;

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
 * Mapped as soon as it is placed, and unmapped before it is released, so the
 * program's view of its image is always exactly the range the loader holds.
 */
static pe_error_t place_and_map_image(PhysAllocator *allocator, const PeHeaders *headers,
                                      PhysRange *out)
{
    pe_error_t error = place_image(allocator, headers, out);
    if (error != PeOk) {
        return error;
    }

    if (!paging_map_win32(*out)) {
        phys_release_range(allocator, *out);
        return PeOutOfMemory;
    }

    return PeOk;
}

static void unmap_and_release_image(PhysAllocator *allocator, PhysRange image)
{
    paging_unmap_win32(image);
    phys_release_range(allocator, image);
}

/*
 * Before the imports, so the only absolute addresses the image holds when
 * relocation runs are the ones the linker put there. The resolver writes
 * kernel addresses into the IAT, and those must not be moved.
 */
static pe_error_t build_image(const PeHeaders *headers, PhysRange file, PhysRange image)
{
    pe_error_t error = pe_map_image(headers, phys_to_virt(file.base), file.size,
                                    phys_to_virt(image.base), image.size);
    if (error != PeOk) {
        return error;
    }

    return pe_relocate_image(headers, phys_to_virt(image.base), image.size, image.base);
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

    pe_error_t error =
        pe_validate(phys_to_virt(file.base), file.size, PeImageExecutable, &loaded.headers);
    if (error != PeOk) {
        return error;
    }

    /*
     * The file is a boot object, which the physical allocator holds for as
     * long as the kernel runs, so it cannot be in the image's way and nothing
     * placed here can land on it (ADR-048).
     */
    error = place_and_map_image(allocator, &loaded.headers, &loaded.image);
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
    error = pe_resolve_imports(&loaded.headers, phys_to_virt(loaded.image.base), loaded.image.size,
                               resolver, context, imports);
    if (error != PeOk) {
        goto cleanup;
    }

    loaded.entry_point = loaded.image.base + loaded.headers.address_of_entry_point;

    *out = loaded;

    return PeOk;

cleanup:
    unmap_and_release_image(allocator, loaded.image);

    return error;
}

pe_error_t app_map_library(PhysAllocator *allocator, PhysRange file, PeHeaders *headers,
                           PhysRange *image)
{
    pe_error_t error = pe_validate(phys_to_virt(file.base), file.size, PeImageLibrary, headers);
    if (error != PeOk) {
        return error;
    }

    /* The file is a boot object, so it cannot be in the image's way (ADR-048). */
    error = place_and_map_image(allocator, headers, image);
    if (error != PeOk) {
        return error;
    }

    error = build_image(headers, file, *image);
    if (error != PeOk) {
        unmap_and_release_image(allocator, *image);
    }

    return error;
}

void app_unmap_library(PhysAllocator *allocator, PhysRange image)
{
    unmap_and_release_image(allocator, image);
}
