/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "exports.h"

#include "system_dlls.h"

/*
 * The names are undecorated: a real KERNEL32 exports WriteFile rather than
 * WriteFile@20 despite the calling convention, and the loader keys resolution
 * on the plain string (ADR-014). Only the DLL name folds case.
 */
bool win32_resolve_export(const char *dll_name, const char *symbol_name, uint32_t *address_out)
{
    const SysDllImage *dll = system_dll_named(dll_name);

    return dll != NULL && system_dll_export(dll, symbol_name, address_out);
}
