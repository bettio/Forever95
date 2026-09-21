/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "app_load.h"

#include "abi.h"
#include "libk.h"
#include "physmap.h"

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
 * can goes to the lowest free slot of the private arena, on the same 64 KiB
 * granularity its preferred base had to keep to, which is where Windows 95
 * was measured putting D13's moved DLL (ADR-054). A preferred base outside the
 * arena is just another one that is taken.
 */
static pe_error_t place_image(AddressSpace *space, const PeHeaders *headers, PhysRange *out)
{
    uint32_t base = 0;
    regions_error_t error = address_space_reserve(
        space, headers->image_base, headers->size_of_image, RegionImage, PAGE_READWRITE, &base);

    if (error == RegionsInvalidAddress) {
        if (!pe_is_relocatable(headers)) {
            return PePreferredBaseUnavailable;
        }

        error = address_space_reserve(space, 0, headers->size_of_image, RegionImage, PAGE_READWRITE,
                                      &base);
    }

    if (error != RegionsOk) {
        return PeOutOfMemory;
    }

    out->base = base;
    out->size = headers->size_of_image;

    return PeOk;
}

/*
 * Committed read-write as soon as it is placed, so the loader can write it
 * through its own addresses, and released whole, which frees every frame.
 */
static pe_error_t place_and_commit_image(AddressSpace *space, const PeHeaders *headers,
                                         PhysRange *out)
{
    pe_error_t error = place_image(space, headers, out);
    if (error != PeOk) {
        return error;
    }

    if (address_space_commit(space, out->base, out->size, PAGE_READWRITE,
                             VmPageWritable | VmPageUser) != RegionsOk) {
        address_space_release(space, out->base);
        return PeOutOfMemory;
    }

    return PeOk;
}

/*
 * The image is written where the program will see it, which is only possible
 * because the program's directory is the one loaded. The file is a boot
 * object, read through the direct map (ADR-054).
 */
static void *image_pointer(PhysRange image)
{
    return (void *) (uintptr_t) image.base;
}

static uint32_t page_down(uint64_t address)
{
    return (uint32_t) (address & ~(uint64_t) (VM_PAGE_SIZE - 1));
}

static uint32_t page_up(uint64_t address)
{
    return (uint32_t) ((address + VM_PAGE_SIZE - 1) & ~(uint64_t) (VM_PAGE_SIZE - 1));
}

/*
 * Every page read-only unless a section that is written to covers it, which
 * also settles a page two sections share. The headers and the padding between
 * sections stay read-only. Pages are recommitted with the new protection, which
 * keeps their frames (ADR-055).
 */
static bool protect_image(AddressSpace *space, const PeHeaders *headers, PhysRange image)
{
    if (address_space_commit(space, image.base, image.size, PAGE_READONLY, VmPageUser) !=
        RegionsOk) {
        return false;
    }

    for (size_t i = 0; i < headers->sections_len; i++) {
        const PeSection *section = &headers->sections[i];
        uint32_t copied = pe_section_copy_size(section);
        uint32_t extent = section->virtual_size > copied ? section->virtual_size : copied;

        if ((section->characteristics & IMAGE_SCN_MEM_WRITE) == 0 || extent == 0) {
            continue;
        }

        uint32_t start = page_down((uint64_t) image.base + section->virtual_address);
        uint32_t end = page_up((uint64_t) image.base + section->virtual_address + extent);

        if (address_space_commit(space, start, end - start, PAGE_READWRITE,
                                 VmPageWritable | VmPageUser) != RegionsOk) {
            return false;
        }
    }

    return true;
}

/*
 * Before the imports, so the only absolute addresses the image holds when
 * relocation runs are the ones the linker put there. The resolver writes
 * kernel addresses into the IAT, and those must not be moved.
 *
 * The protection is final before the imports are written. The IAT is written
 * by the kernel, and ring 0 writes a read-only page on an 80386 whatever it
 * says, because CR0.WP is never set (ADR-053).
 */
static pe_error_t build_image(AddressSpace *space, const PeHeaders *headers, PhysRange file,
                              PhysRange image)
{
    pe_error_t error =
        pe_map_image(headers, phys_to_virt(file.base), file.size, image_pointer(image), image.size);
    if (error != PeOk) {
        return error;
    }

    error = pe_relocate_image(headers, image_pointer(image), image.size, image.base);
    if (error != PeOk) {
        return error;
    }

    return protect_image(space, headers, image) ? PeOk : PeOutOfMemory;
}

pe_error_t app_load_image(AddressSpace *space, PhysRange file, pe_resolver_t resolver,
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
     * long as the kernel runs, and the image is somewhere else entirely: in the
     * program's address space, backed by frames of its own (ADR-048, ADR-054).
     */
    error = place_and_commit_image(space, &loaded.headers, &loaded.image);
    if (error != PeOk) {
        return error;
    }

    error = build_image(space, &loaded.headers, file, loaded.image);
    if (error != PeOk) {
        goto cleanup;
    }

    /*
     * Imports are resolved against the mapped image and before the entry point
     * is handed out, inside the same unwind, so a program whose imports cannot
     * be satisfied leaves no reserved range behind and no address a caller
     * could mistake for a runnable one.
     */
    error = pe_resolve_imports(&loaded.headers, image_pointer(loaded.image), loaded.image.size,
                               resolver, context, imports);
    if (error != PeOk) {
        goto cleanup;
    }

    loaded.entry_point = loaded.image.base + loaded.headers.address_of_entry_point;

    *out = loaded;

    return PeOk;

cleanup:
    address_space_release(space, loaded.image.base);

    return error;
}

pe_error_t app_map_library(AddressSpace *space, PhysRange file, PeHeaders *headers,
                           PhysRange *image)
{
    pe_error_t error = pe_validate(phys_to_virt(file.base), file.size, PeImageLibrary, headers);
    if (error != PeOk) {
        return error;
    }

    error = place_and_commit_image(space, headers, image);
    if (error != PeOk) {
        return error;
    }

    error = build_image(space, headers, file, *image);
    if (error != PeOk) {
        address_space_release(space, image->base);
    }

    return error;
}

void app_unmap_library(AddressSpace *space, PhysRange image)
{
    address_space_release(space, image.base);
}
