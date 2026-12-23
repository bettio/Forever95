/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: these are the entry points a PE32 binary calls, so they keep
 * the Windows names, casing and parameter names the image was compiled against
 * (AVMCCS-S001, ADR-016).
 *
 * Resources as data, which Minesweeper reads its bitmaps through. Windows
 * 95's answers are Q53GAME's: an HRSRC is the address of the resource's data
 * entry in the module, inside its image; LoadResource answers the data's own
 * address, the same every time, and LockResource hands it back unchanged;
 * FreeResource is FALSE; and nothing here touches the last error, a resource
 * that is not there included.
 */

#include "kernel32.h"

#include "libk.h"
#include "module_resources.h"
#include "process.h"
#include "thread.h"

/* A module loaded as data is named by its odd handle, its base plus one (Q82RISK datafile). */
static uint32_t module_of(DWORD hModule)
{
    return hModule != 0 ? hModule & ~(DWORD) K32_DATA_MODULE : process_image_base();
}

/* A NULL module is the program's own (Q53GAME null_mod). */
DWORD WINAPI k32_FindResourceA(DWORD hModule, const char *lpName, const char *lpType)
{
    uint32_t instance = module_of(hModule);
    PeResourceSource source;
    PeResourceName name;
    PeResourceName type;
    PeResourceData data;

    if (!module_resources(instance, &source) || !module_resource_name(lpName, &name) ||
        !module_resource_name(lpType, &type) ||
        pe_resource_find(&source, &type, &name, &data) != PeResourceFound) {
        return 0;
    }

    return instance + data.entry_rva;
}

/*
 * FindResourceExA is FindResourceA's search with the language asked for
 * leading it (pe_resource_find_language; PROVISIONAL): its arguments put the
 * type before the name, and a language the resource lacks, outside the
 * languages that search tries, finds nothing, the last error untouched.
 */
DWORD WINAPI k32_FindResourceExA(DWORD hModule, const char *lpType, const char *lpName,
                                 WORD wLanguage)
{
    uint32_t instance = module_of(hModule);
    PeResourceSource source;
    PeResourceName name;
    PeResourceName type;
    PeResourceData data;

    if (!module_resources(instance, &source) || !module_resource_name(lpName, &name) ||
        !module_resource_name(lpType, &type) ||
        pe_resource_find_language(&source, &type, &name, wLanguage, &data) != PeResourceFound) {
        return 0;
    }

    return instance + data.entry_rva;
}

/* The data entry an HRSRC names, read back from the module it is in. */
static bool entry_of(DWORD hModule, DWORD hResInfo, PeResourceData *data_out)
{
    uint32_t instance = module_of(hModule);
    PeResourceSource source;

    return hResInfo > instance && module_resources(instance, &source) &&
           pe_resource_entry(&source, hResInfo - instance, data_out) == PeResourceFound;
}

/*
 * Q53GAME load_null: no HRSRC still answers something that is not NULL.
 * What it is was not printed; the module's base is answered (PROVISIONAL).
 */
DWORD WINAPI k32_LoadResource(DWORD hModule, DWORD hResInfo)
{
    PeResourceData data;

    if (hResInfo == 0) {
        return module_of(hModule);
    }
    if (!entry_of(hModule, hResInfo, &data)) {
        return 0;
    }

    return module_of(hModule) + data.rva;
}

void *WINAPI k32_LockResource(DWORD hResData)
{
    return (void *) (uintptr_t) hResData;
}

DWORD WINAPI k32_SizeofResource(DWORD hModule, DWORD hResInfo)
{
    PeResourceData data;

    return entry_of(hModule, hResInfo, &data) ? data.size : 0;
}

/* A resource is part of its image and is never freed (Q53GAME free, free2). */
BOOL WINAPI k32_FreeResource(DWORD hResData)
{
    (void) hResData;

    return FALSE;
}

/*
 * The type's directory in its own order: its named resources first, then its
 * numbered ones, each given to the callback with the module and the type as
 * the caller spelt them, until one answers 0, which is the enumeration's own
 * answer. A module without resources and a type it does not have are FALSE
 * with the last error left alone; a type that is no name is 87, and a module
 * that is not there 126 (Q113RES no_module).
 *
 * A name past PE_RESOURCE_NAME_MAX, which FindResourceA would not find here
 * either, is left out. An exception the callback leaves alone ends the program
 * here (ADR-266), where Windows 95's call answers FALSE (PROVISIONAL).
 */
BOOL WINAPI k32_EnumResourceNamesA(DWORD hModule, const char *lpType, DWORD lpEnumFunc,
                                   DWORD lParam)
{
    PeResourceSource source;
    PeResourceName type;

    if (!module_resource_name(lpType, &type)) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    if (!module_resources(module_of(hModule), &source)) {
        thread_set_last_error(ERROR_MOD_NOT_FOUND);
        return FALSE;
    }

    uint32_t count = pe_resource_count(&source, &type);

    for (uint32_t index = 0; index < count; index++) {
        PeResourceName name;
        uint32_t answer = 0;

        if (pe_resource_nth(&source, &type, index, &name) != PeResourceFound) {
            continue;
        }

        uint32_t arguments[] = {hModule, (uint32_t) (uintptr_t) lpType, name.id, lParam};
        uint32_t name_size = name.by_id ? 0 : (uint32_t) strlen(name.name) + 1;
        bool called = name.by_id ? process_call_user(lpEnumFunc, arguments, 4, &answer)
                                 : process_call_user_with(lpEnumFunc, arguments, 4, name.name,
                                                          name_size, 2, NULL, &answer);

        if (!called) {
            process_abort("resource enumeration depth");
        }
        if (answer == 0) {
            return FALSE;
        }
    }

    return count != 0;
}
