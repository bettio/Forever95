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

#include "module_resources.h"
#include "process.h"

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
