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
typedef struct
{
    PeHeaders headers;
    PhysRange staging;
    PhysRange image;
    uint32_t entry_point;
} LoadedImage;

/**
 * @brief Validate a boot module and build its image at the preferred base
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
 * @param resolver Supplies the address for each imported name
 * @param[out] out Receives the loaded image, untouched on failure
 * @param[out] imports Receives the import counts, and the name that failed if one did
 * @return PeOk, or the reason the application could not be loaded
 */
pe_error_t app_load_image(PhysAllocator *allocator, const BootModule *module,
                          pe_resolver_t resolver, LoadedImage *out, PeImportSummary *imports);

#ifdef __cplusplus
}
#endif

#endif /* _APP_LOAD_H_ */
