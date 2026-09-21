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
 * on the plain string (ADR-014).
 */
typedef struct
{
    const char *name;
    uint32_t address;
} Win32Export;

#define KERNEL32_EXPORT_ENTRY(name) {#name, (uint32_t) (uintptr_t) k32_##name},

static const Win32Export kernel32_exports[] = {KERNEL32_EXPORTS(KERNEL32_EXPORT_ENTRY)};

#define KERNEL32_EXPORTS_LEN (sizeof(kernel32_exports) / sizeof(kernel32_exports[0]))

/* Counted on its own list, so an extension can never make up for a lost name. */
#define KERNEL32_COUNT_ENTRY(name) +1

_Static_assert(0 KERNEL32_HISTORICAL(KERNEL32_COUNT_ENTRY) == 17,
               "the historical import set is seventeen names");

bool win32_resolve_export(const char *dll_name, const char *symbol_name, uint32_t *address_out)
{
    if (libk_strcasecmp(dll_name, "KERNEL32.DLL") != 0) {
        return false;
    }

    /* Exported names are matched exactly; only the DLL name folds case. */
    for (size_t i = 0; i < KERNEL32_EXPORTS_LEN; i++) {
        if (strcmp(kernel32_exports[i].name, symbol_name) == 0) {
            *address_out = kernel32_exports[i].address;
            return true;
        }
    }

    return false;
}
