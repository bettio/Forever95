/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _APP_LOAD_H_
#define _APP_LOAD_H_

#ifdef __cplusplus
extern "C" {
#endif

#include "address_space.h"
#include "format.h"
#include "phys.h"

/*
 * What the loader leaves behind: the parsed headers, the file it was mapped
 * from, the image's range of the program's address space, and where execution
 * will start. The image is a region of that space from the moment it is
 * placed, so VirtualAlloc can never hand out addresses inside it (ADR-011,
 * ADR-054).
 *
 * headers.image_base stays the preferred base the file asked for, and image is
 * where the image actually is. The two differ only for an image that was
 * relocated.
 */
typedef struct
{
    PeHeaders headers;
    /* The boot object's bytes, which the loader reads and never writes. */
    PhysRange file;
    PhysRange image;
    uint32_t entry_point;
} LoadedImage;

/*
 * kernel-abi.md requires at least 64 KiB, four byte aligned. This is the
 * figure ADR-007 picked. It is a reservation like any other, so it starts on
 * the 64 KiB allocation granularity.
 */
#define APP_STACK_SIZE (256U * 1024U)

/**
 * @brief Reserve and commit the stack the application will run on
 *
 * It takes the lowest free slot in the private arena, so it is reserved after
 * the program and its DLLs are placed, which leaves their preferred bases and
 * the slots just above the program to them (ADR-054).
 *
 * @param space The program's address space
 * @param[out] out Receives the stack range
 * @return PeOk, or PeOutOfMemory
 */
pe_error_t app_reserve_stack(AddressSpace *space, PhysRange *out);

/**
 * @brief Validate a boot module and build its image, relocated if it has to be
 *
 * The image goes at its preferred base when that range of the private arena is
 * free. Otherwise an image with a relocation table goes to the lowest free slot
 * and is rebased there, and one without is refused (ADR-036, ADR-054). It is
 * written through its own addresses, so the space must be the one loaded.
 *
 * The file is a boot object, read in place and never written (ADR-048).
 *
 * The import resolver is passed in rather than reached for, so that this
 * layer joins mm and pe without either of them, or itself, having to know
 * what the Win32 entry points do (ADR-022).
 *
 * @param space The program's address space, loaded in CR3
 * @param file The executable's bytes, which stay the caller's
 * @param resolver Supplies the address for each import
 * @param context Passed to the resolver
 * @param[out] out Receives the loaded image, untouched on failure
 * @param[out] imports Receives the import counts, and the name that failed if one did
 * @return PeOk, or the reason the application could not be loaded
 */
pe_error_t app_load_image(AddressSpace *space, PhysRange file, pe_resolver_t resolver,
                          void *context, LoadedImage *out, PeImportSummary *imports);

/**
 * @brief Place a DLL's image, mapped and relocated, with its imports untouched
 *
 * The same placement as the program's, preferred base first (ADR-036), from a
 * file that is a boot object (ADR-048). Its imports are left to
 * the caller, which has to register the DLL before resolving them so that
 * DLLs that import each other load once each.
 *
 * @param space The program's address space, loaded in CR3
 * @param file The DLL file's bytes, which stay the caller's
 * @param[out] headers Receives the DLL's headers
 * @param[out] image Receives the range the image was placed in
 * @return PeOk, or the reason the DLL could not be placed; nothing is held
 * on failure
 */
pe_error_t app_map_library(AddressSpace *space, PhysRange file, PeHeaders *headers,
                           PhysRange *image);

/**
 * @brief Give back what app_map_library or app_load_image placed, every frame of it
 */
void app_unmap_library(AddressSpace *space, PhysRange image);

#ifdef __cplusplus
}
#endif

#endif /* _APP_LOAD_H_ */
