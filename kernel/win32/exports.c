/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "exports.h"

#include <stddef.h>

#include "k32_image.h"
#include "k32_registry.h"
#include "libk.h"

/*
 * The names are undecorated: a real KERNEL32 exports WriteFile rather than
 * WriteFile@20 despite the calling convention, and the loader keys resolution
 * on the plain string (ADR-014).
 *
 * What a name resolves to is its thunk in the image at 0xBFF70000, never the
 * kernel function behind it. A program reaches KERNEL32 only through the
 * syscall gate, whether through its import table or GetProcAddress
 * (ADR-057).
 */
bool win32_resolve_export(const char *dll_name, const char *symbol_name, uint32_t *address_out)
{
    if (libk_strcasecmp(dll_name, "KERNEL32.DLL") != 0) {
        return false;
    }

    /* Exported names are matched exactly; only the DLL name folds case. */
    uint32_t id;
    if (!k32_registry_find(symbol_name, &id)) {
        return false;
    }

    *address_out = k32_image_thunk_address(id);

    return true;
}
