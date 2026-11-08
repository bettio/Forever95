/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "k32_image.h"
#include "kernel32.h"
#include "libk.h"
#include "modules.h"
#include "process.h"
#include "process_env.h"
#include "system_dlls.h"
#include "thread.h"

/*
 * The longest name the program can hand in. Nothing in the module catalog has
 * a path near it, so a longer one names nothing.
 */
#define NAME_ARGUMENT_SIZE 256

/*
 * A name is copied before it is looked at, so no lookup ever reads the
 * program's memory. A name too long to copy is one no module has, which is a
 * different answer from one that could not be read (ADR-057).
 */
static bool copy_name(const char *name, char copy[NAME_ARGUMENT_SIZE], DWORD too_long_error)
{
    switch (process_user_string(copy, NAME_ARGUMENT_SIZE, name)) {
    case UserAccessOk:
        return true;
    case UserAccessTooLong:
        thread_set_last_error(too_long_error);
        return false;
    case UserAccessFault:
    default:
        thread_set_last_error(ERROR_NOACCESS);
        return false;
    }
}

/* The program answers to the file name its path ends in, as a DLL does. */
static bool names_program(const char *canonical)
{
    char program[MODULES_NAME_SIZE];

    return modules_canonical_name(process_env_module_path(process_env()), program) &&
           strcmp(canonical, program) == 0;
}

DWORD WINAPI k32_GetModuleHandleA(const char *lpModuleName)
{
    char canonical[MODULES_NAME_SIZE];
    char name[NAME_ARGUMENT_SIZE];

    if (lpModuleName == NULL) {
        return process_image_base();
    }

    if (!copy_name(lpModuleName, name, ERROR_MOD_NOT_FOUND)) {
        return 0;
    }

    if (modules_canonical_name(name, canonical)) {
        const SysDllImage *system = system_dll_named(canonical);

        if (system != NULL) {
            return system->base;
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
 * packs both into one argument. Windows 95's KERNEL32 refuses any ordinal of
 * its own with ERROR_NOT_SUPPORTED, though a program's imports may bind by
 * them (ADR-164); the other system DLLs have names only until their ordinals
 * are Windows 95's. The program's own image is never searched: the handles
 * that work are the ones LoadLibraryA and the program's imports hand out
 * (ADR-045).
 */
DWORD WINAPI k32_GetProcAddress(DWORD hModule, const char *lpProcName)
{
    uint32_t ordinal = (uint32_t) (uintptr_t) lpProcName;
    bool by_ordinal = (ordinal & 0xFFFF0000U) == 0;
    char name[NAME_ARGUMENT_SIZE];
    uint32_t address;

    if (!by_ordinal && !copy_name(lpProcName, name, ERROR_PROC_NOT_FOUND)) {
        return 0;
    }

    const SysDllImage *system = system_dll_at(hModule);

    if (system != NULL) {
        if (!by_ordinal && system_dll_export(system, name, &address)) {
            return address;
        }

        thread_set_last_error(by_ordinal && system->base == K32_IMAGE_BASE ? ERROR_NOT_SUPPORTED
                                                                           : ERROR_PROC_NOT_FOUND);

        return 0;
    }

    const Module *module = modules_find_handle(process_modules(), hModule);

    if (module == NULL) {
        thread_set_last_error(ERROR_INVALID_HANDLE);

        return 0;
    }

    if (modules_export(module, by_ordinal ? NULL : name, ordinal, &address) != PeOk) {
        thread_set_last_error(ERROR_PROC_NOT_FOUND);

        return 0;
    }

    return address;
}

/*
 * Win32's codes for why a load failed. Windows 95's own have not been
 * measured (ADR-045), save one: a file that is no program is 193 (Q54PROC
 * text, from CreateProcessA and WinExec alike).
 */
DWORD k32_load_error(pe_error_t error)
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
    char name[NAME_ARGUMENT_SIZE];
    uint32_t handle;

    if (lpLibFileName == NULL) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);

        return 0;
    }

    if (!copy_name(lpLibFileName, name, ERROR_MOD_NOT_FOUND)) {
        return 0;
    }

    /* Neither a system DLL nor the program can be loaded, or unloaded; both simply are. */
    if (modules_canonical_name(name, canonical)) {
        const SysDllImage *system = system_dll_named(canonical);

        if (system != NULL) {
            return system->base;
        }

        if (names_program(canonical)) {
            return process_image_base();
        }
    }

    pe_error_t error = process_load_library(name, &handle);

    if (error != PeOk) {
        thread_set_last_error(k32_load_error(error));

        return 0;
    }

    return handle;
}

BOOL WINAPI k32_FreeLibrary(DWORD hLibModule)
{
    if (system_dll_at(hLibModule) != NULL || hLibModule == process_image_base()) {
        return TRUE;
    }

    if (!process_free_library(hLibModule)) {
        thread_set_last_error(ERROR_INVALID_HANDLE);

        return FALSE;
    }

    return TRUE;
}

/*
 * On Windows 95 the module's DllMain is told no more of threads starting and
 * ending; nothing here tells a DllMain of threads yet (DLL_THREAD_ATTACH is
 * not built), so answering is all there is to do. The program's own image
 * counts as a module and NULL does not (Q42SYS dtlc_exe, dtlc_null); a value
 * that names no module answers as NULL does, PROVISIONAL.
 */
BOOL WINAPI k32_DisableThreadLibraryCalls(DWORD hLibModule)
{
    if (hLibModule != 0 &&
        (hLibModule == process_image_base() || system_dll_at(hLibModule) != NULL ||
         modules_find_handle(process_modules(), hLibModule) != NULL)) {
        return TRUE;
    }

    thread_set_last_error(ERROR_GEN_FAILURE);

    return FALSE;
}
