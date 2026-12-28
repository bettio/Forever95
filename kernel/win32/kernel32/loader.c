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
#include "load_set.h"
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
#define LOAD_LIBRARY_AS_DATAFILE 0x00000002U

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

/* A name with no directory and no drive in it. */
static bool is_bare(const char *name)
{
    for (; *name != '\0'; name++) {
        if (*name == '\\' || *name == '/' || *name == ':') {
            return false;
        }
    }

    return true;
}

static size_t slot_of(const Module *module)
{
    return module->slot;
}

/* The module's own full path, in capitals, or "" for a module of the boot's catalog. */
static const char *own_path(const Module *module)
{
    return process_module_path(process_current(), slot_of(module));
}

/* @p path, as it is, in any case, is @p own, a path in capitals. */
static bool same_path(const char *path, const char *own)
{
    if (own[0] == '\0') {
        return false;
    }
    for (; *path != '\0'; path++, own++) {
        char c = *path >= 'a' && *path <= 'z' ? (char) (*path - 'a' + 'A') : *path;

        if (c != *own) {
            return false;
        }
    }

    return *own == '\0';
}

/* @p path, as it is, in any case, is the module's full path, its names long or short. */
static bool is_own_path(const Module *module, const char *path)
{
    return same_path(path, own_path(module)) ||
           same_path(path, process_module_short_path(process_current(), slot_of(module)));
}

/*
 * Q73NAME: a path names a module from a drive only as its own full path does,
 * in any case, and is never resolved: a relative path, or one through "." or
 * "..", names nothing even while that very file is loaded (73N:16-24). Two
 * copies of one name from two directories are two modules, each named by its
 * own path (73N:26-27). With @p catalog, a module of the boot's catalog, which
 * has no path of its own, answers to any path ending in its name (PROVISIONAL).
 * Returns the module's handle, or 0.
 */
static uint32_t module_by_path(const char *canonical, const char *path, bool catalog)
{
    const ModuleRegistry *registry = process_modules();
    uint32_t unnamed = 0;

    for (size_t slot = 0; slot < modules_slots(registry); slot++) {
        const Module *module = modules_at(registry, slot);

        if (!module->in_use || strcmp(module->name, canonical) != 0) {
            continue;
        }
        if (is_own_path(module, path)) {
            return module->image.base;
        }
        if (catalog && own_path(module)[0] == '\0') {
            unnamed = module->image.base;
        }
    }

    return unnamed;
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

        /* A bare name answers the copy of that name loaded last (73N:28-31). */
        const Module *module = is_bare(name) ? modules_find(process_modules(), canonical) : NULL;
        uint32_t handle = is_bare(name) ? 0 : module_by_path(canonical, name, true);

        if (module != NULL) {
            return module->image.base;
        }
        if (handle != 0) {
            return handle;
        }
    }

    thread_set_last_error(ERROR_MOD_NOT_FOUND);

    return 0;
}

/*
 * A name whose upper sixteen bits are zero is an ordinal, which is how Win32
 * packs both into one argument. Windows 95's KERNEL32 refuses any ordinal of
 * its own with ERROR_NOT_SUPPORTED, though a program's imports may bind by
 * them (ADR-164); the other system DLLs answer theirs and leave the last error
 * alone (Q80SHL ord, Q62SVC). The program's own image is never searched: the
 * handles that work are the ones LoadLibraryA and the program's imports hand
 * out (ADR-045).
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
        bool kernel32 = system->base == K32_IMAGE_BASE;

        if (by_ordinal && !kernel32 && system_dll_export_ordinal(system, ordinal, &address)) {
            return address;
        }
        if (!by_ordinal && system_dll_export(system, name, &address)) {
            return address;
        }

        thread_set_last_error(by_ordinal && kernel32 ? ERROR_NOT_SUPPORTED : ERROR_PROC_NOT_FOUND);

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
 * Win32's codes for why a load failed (ADR-045). A file that is no program is
 * 193 (Q54PROC text, from CreateProcessA and WinExec alike); where another
 * probe has measured one, it is named beside it.
 */
DWORD k32_load_error(pe_error_t error)
{
    switch (error) {
    case PeDllNotFound:
        /* Q73LOAD ll, and Q63RISK's start with a DLL missing: not NT's 126. */
        return ERROR_DLL_NOT_FOUND;
    case PeUnknownImport:
    case PeForwardedExport:
    case PeOrdinalImportUnsupported:
        return ERROR_PROC_NOT_FOUND;
    case PeDllInitFailed:
        return ERROR_DLL_INIT_FAILED;
    case PeSixteenBit:
        /* LoadLibraryA of an NE library or program (W1 Q101CH32); as data it is 11. */
        return ERROR_GEN_FAILURE;
    case PeOutOfMemory:
    case PePreferredBaseUnavailable:
    case PeTooManyImportDlls:
        return ERROR_NOT_ENOUGH_MEMORY;
    default:
        return ERROR_BAD_EXE_FORMAT;
    }
}

/*
 * A DLL a drive holds is read whole, with every DLL its imports reach that a
 * drive holds, before the load, which never waits (ADR-200): by the path
 * given, made full, or a bare name looked for where an import is, in the
 * caller's places (Q73LOAD ll). A bare name loaded already is the registry's
 * to answer, the copy loaded last; a path names the module loaded from that
 * very file, in *same_out, or else a new one, even beside a copy of its name
 * from another directory (73N:26-27, 39). A name no drive holds is the
 * catalog's. *set_out stays NULL but for a file read. Kept out of line, or its
 * two paths would stay on the stack through every DllMain, which nest loads 8
 * deep.
 */
__attribute__((noinline)) static DWORD library_from_drive(const char *name, const char *canonical,
                                                          bool as_data, LoadSet **set_out,
                                                          ProcessDriveFiles *drive,
                                                          uint32_t *same_out)
{
    char full[FILE_PATH_MAX];
    char path[FILE_PATH_MAX];
    bool has_path = kernel32_environment_value("PATH", path, sizeof(path));
    int32_t part;
    void *room;

    *set_out = NULL;
    *same_out = 0;
    if (is_bare(name)) {
        if (modules_find(process_modules(), canonical) != NULL ||
            !kernel32_search(process_env_module_path(process_env()), process_current_directory(),
                             has_path ? path : NULL, canonical, full)) {
            return ERROR_SUCCESS;
        }
    } else {
        if (process_path_full(name, full, &part) != FilePathOk) {
            return ERROR_SUCCESS;
        }
        *same_out = module_by_path(canonical, full, false);
        if (*same_out != 0 || !k32_file_on_drive(full)) {
            return ERROR_SUCCESS;
        }
    }

    DWORD error = load_set_begin(set_out, 0, &room);

    if (error != ERROR_SUCCESS) {
        *set_out = NULL;
        return error;
    }
    error = load_set_library(*set_out, full, canonical);
    if (as_data && (*set_out)->count > 0 && (*set_out)->files[0].kind == PeFileNe) {
        error = ERROR_BAD_FORMAT;
    }
    if (error == ERROR_SUCCESS) {
        LoadPlaces places = {process_env_module_path(process_env()), process_current_directory(),
                             has_path ? path : NULL, process_modules()};

        error = load_set_imports(*set_out, &places);
    }
    if (error != ERROR_SUCCESS) {
        load_set_end(*set_out);
        *set_out = NULL;
        return error;
    }
    k32_drive_files_of(*set_out, (*set_out)->files[0].bytes, (*set_out)->files[0].path, drive);

    return ERROR_SUCCESS;
}

/*
 * LoadLibraryA's work, and LoadLibraryExA's: as data, the module is mapped
 * for its resources alone and its handle is odd, its base plus one, which
 * FindResourceA takes and LoadMenuA does not (Q82RISK datafile). A 16-bit
 * module answers 31, and 11 as data (W1 Q101CH32).
 */
static DWORD load_library(const char *lpLibFileName, bool as_data)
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

    bool named = modules_canonical_name(name, canonical);

    /* Neither a system DLL nor the program can be loaded, or unloaded; both simply are. */
    if (named) {
        const SysDllImage *system = system_dll_named(canonical);

        if (system != NULL) {
            return system->base | (as_data ? K32_DATA_MODULE : 0);
        }

        if (names_program(canonical)) {
            return process_image_base() | (as_data ? K32_DATA_MODULE : 0);
        }
    }

    LoadSet *set = NULL;
    ProcessDriveFiles drive;
    uint32_t same = 0;
    DWORD read =
        named ? library_from_drive(name, canonical, as_data, &set, &drive, &same) : ERROR_SUCCESS;

    if (read != ERROR_SUCCESS) {
        thread_set_last_error(read);

        return 0;
    }
    /* The same path loaded again is its module, one more reference on it (73N:39). */
    if (!as_data && same != 0 && modules_retain(process_modules(), same)) {
        return same;
    }

    /*
     * The registry asks the thread's drive files first: this load's, or none,
     * so that a DllMain's own load never reads its caller's.
     */
    Thread *thread = thread_current();
    const void *outer = thread->wait.drive_files;

    thread->wait.drive_files = set != NULL ? &drive : NULL;
    /* A file read from a drive is a module of its own, a copy of its name loaded or not. */
    pe_error_t error = as_data ? process_load_data(name, &handle)
                               : process_load_library(name, set != NULL, &handle);

    thread->wait.drive_files = outer;
    if (set != NULL) {
        load_set_end(set);
    }

    if (error != PeOk) {
        thread_set_last_error(as_data && error == PeSixteenBit ? ERROR_BAD_FORMAT
                                                               : k32_load_error(error));

        return 0;
    }

    return as_data ? handle | K32_DATA_MODULE : handle;
}

DWORD WINAPI k32_LoadLibraryA(const char *lpLibFileName)
{
    return load_library(lpLibFileName, false);
}

/*
 * Without flags it is LoadLibraryA. LOAD_LIBRARY_AS_DATAFILE loads the file
 * as data (Q82RISK); the other flags load it as LoadLibraryA does
 * (PROVISIONAL: not measured). hFile must be NULL, as documented.
 */
DWORD WINAPI k32_LoadLibraryExA(const char *lpLibFileName, DWORD hFile, DWORD dwFlags)
{
    if (hFile != 0) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);

        return 0;
    }

    return load_library(lpLibFileName, (dwFlags & LOAD_LIBRARY_AS_DATAFILE) != 0);
}

BOOL WINAPI k32_FreeLibrary(DWORD hLibModule)
{
    /* A module loaded as data is named by its odd handle. */
    if ((hLibModule & K32_DATA_MODULE) != 0) {
        const Module *module =
            modules_find_handle(process_modules(), hLibModule & ~(DWORD) K32_DATA_MODULE);

        if (module != NULL && module->data &&
            process_free_library(hLibModule & ~(DWORD) K32_DATA_MODULE)) {
            return TRUE;
        }
        thread_set_last_error(ERROR_INVALID_HANDLE);

        return FALSE;
    }

    if (system_dll_at(hLibModule) != NULL || hLibModule == process_image_base()) {
        return TRUE;
    }

    if (!process_free_library(hLibModule)) {
        thread_set_last_error(ERROR_INVALID_HANDLE);

        return FALSE;
    }

    return TRUE;
}

/* For a thread that runs the library's own code, which has nothing to come back to after it. */
void WINAPI k32_FreeLibraryAndExitThread(DWORD hLibModule, DWORD dwExitCode)
{
    (void) k32_FreeLibrary(hLibModule);
    process_end_thread(dwExitCode);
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
