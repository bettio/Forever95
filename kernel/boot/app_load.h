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

#include "boot_info.h"
#include "format.h"
#include "phys.h"

/*
 * What the loader leaves behind: the parsed headers, the staging copy of the
 * file, the image range it now holds, and where execution will start. The
 * image range is kept because the Win32 region allocator has to be told about
 * it at M11, or VirtualAlloc could hand back addresses inside the running
 * program (ADR-011).
 */
/*
 * headers.image_base stays the preferred base the file asked for, and image is
 * where the image actually is. The two differ only for an image that was
 * relocated.
 */
typedef struct
{
    PeHeaders headers;
    PhysRange staging;
    PhysRange image;
    uint32_t entry_point;
} LoadedImage;

/*
 * kernel-abi.md requires at least 64 KiB, four byte aligned. This is the
 * figure ADR-007 picked; page alignment costs nothing and keeps the range
 * readable in a log.
 */
#define APP_STACK_SIZE (256U * 1024U)
#define APP_STACK_ALIGNMENT 4096U

/**
 * @brief Set aside the stack the application will run on
 *
 * Allocation is highest fit, so the stack lands far from the low addresses a
 * PE image wants, without that having to be arranged.
 *
 * @param allocator Physical ranges, updated to hold the stack
 * @param[out] out Receives the stack range
 * @return PeOk, or PeOutOfMemory
 */
pe_error_t app_reserve_stack(PhysAllocator *allocator, PhysRange *out);

/**
 * @brief Validate a boot module and build its image, relocated if it has to be
 *
 * The image goes at its preferred base when that range is free. Otherwise an
 * image with a relocation table goes wherever there is room and is rebased
 * there, and one without is refused (ADR-036).
 *
 * The module bytes are copied into memory the kernel owns before anything is
 * written to the image, so that where the bootloader happened to place them
 * cannot collide with where the image has to go (ADR-010).
 *
 * The import resolver is passed in rather than reached for, so that this
 * layer joins mm and pe without either of them, or itself, having to know
 * what the Win32 entry points do (ADR-022).
 *
 * @param allocator Physical ranges, updated to hold the image and the staging copy
 * @param module Boot module holding the executable
 * @param resolver Supplies the address for each import
 * @param context Passed to the resolver
 * @param[out] out Receives the loaded image, untouched on failure
 * @param[out] imports Receives the import counts, and the name that failed if one did
 * @return PeOk, or the reason the application could not be loaded
 */
pe_error_t app_load_image(PhysAllocator *allocator, const BootModule *module,
                          pe_resolver_t resolver, void *context, LoadedImage *out,
                          PeImportSummary *imports);

/**
 * @brief Place a DLL's image, mapped and relocated, with its imports untouched
 *
 * The same placement as the program's, preferred base first (ADR-036), from a
 * file that is already a kernel-owned copy (ADR-042). Its imports are left to
 * the caller, which has to register the DLL before resolving them so that
 * DLLs that import each other load once each.
 *
 * @param allocator Physical ranges, updated to hold the image
 * @param file The staged DLL file, which stays the caller's
 * @param[out] headers Receives the DLL's headers
 * @param[out] image Receives the range the image was placed in
 * @return PeOk, or the reason the DLL could not be placed; nothing is held
 * on failure
 */
pe_error_t app_map_library(PhysAllocator *allocator, PhysRange file, PeHeaders *headers,
                           PhysRange *image);

/**
 * @brief Give back what app_map_library placed
 */
void app_unmap_library(PhysAllocator *allocator, PhysRange image);

/**
 * @brief Move the standard input module into memory the kernel owns
 *
 * The module is copied out and its range released before the image is placed,
 * so an input the bootloader happened to put where the image wants to go
 * cannot keep it from going there (ADR-035). The copy is exclusive, which
 * makes it impossible for anything allocated later to land on top of it.
 *
 * @param allocator Physical ranges, updated to hold the copy
 * @param module Boot module holding the input bytes
 * @param[out] out Receives the copy; an empty module gives an empty range
 * @return PeOk, or PeOutOfMemory
 */
pe_error_t app_load_input(PhysAllocator *allocator, const BootModule *module, PhysRange *out);

#ifdef __cplusplus
}
#endif

#endif /* _APP_LOAD_H_ */
