/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "exports.h"

#include <stddef.h>

#include "abi.h"
#include "kernel32.h"
#include "libk.h"

/*
 * The names are undecorated: a real KERNEL32 exports WriteFile rather than
 * WriteFile@20 despite the calling convention, and the loader keys resolution
 * on the plain string (ADR-014). The table is indexed by syscall ID.
 */
#define KERNEL32_EXPORT_ADDRESS(name, arg_bytes) (uint32_t) (uintptr_t) k32_##name,

static const uint32_t kernel32_addresses[] = {KERNEL32_EXPORTS(KERNEL32_EXPORT_ADDRESS)};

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

    *address_out = kernel32_addresses[id];

    return true;
}
