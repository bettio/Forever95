/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "exports.h"
#include "kernel32.h"
#include "libk.h"
#include "modules.h"
#include "process.h"
#include "thread.h"

/* The program answers to the file name its path ends in, as a DLL does. */
static bool names_program(const char *canonical)
{
    char program[MODULES_NAME_SIZE];

    return modules_canonical_name(process_module_path(), program) &&
           strcmp(canonical, program) == 0;
}

DWORD WINAPI k32_GetModuleHandleA(const char *lpModuleName)
{
    char canonical[MODULES_NAME_SIZE];

    if (lpModuleName == NULL) {
        return process_image_base();
    }

    if (modules_canonical_name(lpModuleName, canonical)) {
        if (strcmp(canonical, PE_SUPPORTED_DLL_NAME) == 0) {
            return MODULES_KERNEL32_HANDLE;
        }

        if (names_program(canonical)) {
            return process_image_base();
        }

        const Module *module = modules_find(process_modules(), canonical);

        if (module != NULL) {
            return module->image.base;
        }
    }

    thread_set_last_error(ERROR_MOD_NOT_FOUND);

    return 0;
}

/*
 * A name whose upper sixteen bits are zero is an ordinal, which is how Win32
 * packs both into one argument. KERNEL32 has names only, as Windows 95's does
 * for GetProcAddress, and the program's own image is never searched: the
 * handles that work are the ones LoadLibraryA and the program's imports hand
 * out (ADR-045).
 */
DWORD WINAPI k32_GetProcAddress(DWORD hModule, const char *lpProcName)
{
    uint32_t ordinal = (uint32_t) (uintptr_t) lpProcName;
    bool by_ordinal = (ordinal & 0xFFFF0000U) == 0;
    uint32_t address;

    if (hModule == MODULES_KERNEL32_HANDLE) {
        if (!by_ordinal && win32_resolve_export(PE_SUPPORTED_DLL_NAME, lpProcName, &address)) {
            return address;
        }

        thread_set_last_error(ERROR_PROC_NOT_FOUND);

        return 0;
    }

    const Module *module = modules_find_handle(process_modules(), hModule);

    if (module == NULL) {
        thread_set_last_error(ERROR_INVALID_HANDLE);

        return 0;
    }

    if (modules_export(module, by_ordinal ? NULL : lpProcName, ordinal, &address) != PeOk) {
        thread_set_last_error(ERROR_PROC_NOT_FOUND);

        return 0;
    }

    return address;
}

/*
 * Win32's codes for why a load failed. Windows 95's own have not been
 * measured (ADR-045).
 */
static DWORD load_error(pe_error_t error)
{
    switch (error) {
    case PeDllNotFound:
        return ERROR_MOD_NOT_FOUND;
    case PeUnknownImport:
    case PeForwardedExport:
    case PeOrdinalImportUnsupported:
        return ERROR_PROC_NOT_FOUND;
    case PeDllInitFailed:
        return ERROR_DLL_INIT_FAILED;
    case PeOutOfMemory:
    case PeImageNotRam:
    case PePreferredBaseUnavailable:
    case PeTooManyImportDlls:
        return ERROR_NOT_ENOUGH_MEMORY;
    default:
        return ERROR_BAD_EXE_FORMAT;
    }
}

DWORD WINAPI k32_LoadLibraryA(const char *lpLibFileName)
{
    char canonical[MODULES_NAME_SIZE];
    uint32_t handle;

    if (lpLibFileName == NULL) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);

        return 0;
    }

    /* Neither KERNEL32 nor the program can be loaded, or unloaded; both simply are. */
    if (modules_canonical_name(lpLibFileName, canonical)) {
        if (strcmp(canonical, PE_SUPPORTED_DLL_NAME) == 0) {
            return MODULES_KERNEL32_HANDLE;
        }

        if (names_program(canonical)) {
            return process_image_base();
        }
    }

    pe_error_t error = process_load_library(lpLibFileName, &handle);

    if (error != PeOk) {
        thread_set_last_error(load_error(error));

        return 0;
    }

    return handle;
}

BOOL WINAPI k32_FreeLibrary(DWORD hLibModule)
{
    if (hLibModule == MODULES_KERNEL32_HANDLE || hLibModule == process_image_base()) {
        return TRUE;
    }

    if (!process_free_library(hLibModule)) {
        thread_set_last_error(ERROR_INVALID_HANDLE);

        return FALSE;
    }

    return TRUE;
}
