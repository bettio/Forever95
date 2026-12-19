/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

/*
 * DDRAW.DLL's exports (ADR-480), meant to answer as DirectX 3's own do, which
 * the reference has as DDRAW.DLL 4.03.00.1096.
 */

#include "directdraw.h"

CRITICAL_SECTION directdraw_lock;
HANDLE directdraw_heap;

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, void *reserved)
{
    (void) instance;
    (void) reserved;

    if (reason == DLL_PROCESS_ATTACH) {
        directdraw_heap = HeapCreate(0, 0x10000UL, 0);
        if (directdraw_heap == NULL) {
            return FALSE;
        }
        InitializeCriticalSection(&directdraw_lock);
    } else if (reason == DLL_PROCESS_DETACH) {
        DeleteCriticalSection(&directdraw_lock);
        HeapDestroy(directdraw_heap);
    }
    return TRUE;
}

BOOL directdraw_same_guid(const GUID *a, const GUID *b)
{
    const BYTE *left = (const BYTE *) a;
    const BYTE *right = (const BYTE *) b;

    for (DWORD index = 0; index < sizeof(GUID); index++) {
        if (left[index] != right[index]) {
            return FALSE;
        }
    }
    return TRUE;
}

void directdraw_zero(void *at, DWORD count)
{
    BYTE *byte = (BYTE *) at;

    for (DWORD index = 0; index < count; index++) {
        byte[index] = 0;
    }
}

/*
 * DirectX 3 refuses a screen of fewer than 8 bits a pixel with a box of its
 * own; ours is always deeper. The drivers a GUID may name are those
 * HKLM\Hardware\DirectDrawDrivers lists, none here, so every GUID but the two
 * values that stand in place of one is unknown.
 */
HRESULT WINAPI DirectDrawCreate(GUID *lpGUID, IDirectDraw **lplpDD, IUnknown *pUnkOuter)
{
    DWORD created_as = 0;
    IDirectDraw *made;

    if (IsBadWritePtr(lplpDD, sizeof(*lplpDD))) {
        return DDERR_INVALIDPARAMS;
    }
    *lplpDD = NULL;
    if (pUnkOuter != NULL) {
        return CLASS_E_NOAGGREGATION;
    }
    if (lpGUID == (GUID *) DDCREATE_HARDWAREONLY || lpGUID == (GUID *) DDCREATE_EMULATIONONLY) {
        created_as = (DWORD) lpGUID;
    } else if (lpGUID != NULL) {
        if (IsBadReadPtr(lpGUID, sizeof(GUID))) {
            return DDERR_INVALIDPARAMS;
        }
        return DDERR_INVALIDDIRECTDRAWGUID;
    }

    EnterCriticalSection(&directdraw_lock);
    made = directdraw_object_create(created_as);
    LeaveCriticalSection(&directdraw_lock);
    if (made == NULL) {
        return DDERR_OUTOFMEMORY;
    }
    *lplpDD = made;
    return DD_OK;
}

/*
 * The primary display first, then the drivers HKLM\Hardware\DirectDrawDrivers
 * lists, unless the callback stopped it; that key names none here. The
 * description is a copy, the program's to change.
 */
HRESULT WINAPI DirectDrawEnumerateA(LPDDENUMCALLBACKA lpCallback, void *lpContext)
{
    static const char primary[] = "Primary Display Driver";
    static char name[] = "display";
    char description[sizeof(primary)];

    if (IsBadCodePtr((const void *) lpCallback)) {
        return DDERR_INVALIDPARAMS;
    }
    for (DWORD index = 0; index < sizeof(primary); index++) {
        description[index] = primary[index];
    }
    lpCallback(NULL, description, name, lpContext);
    return DD_OK;
}

/* DirectX 3 has no wide enumeration on Windows 95. */
HRESULT WINAPI DirectDrawEnumerateW(void *lpCallback, void *lpContext)
{
    (void) lpCallback;
    (void) lpContext;

    return DDERR_UNSUPPORTED;
}

HRESULT WINAPI DllCanUnloadNow(void)
{
    BOOL alive;

    EnterCriticalSection(&directdraw_lock);
    alive = directdraw_objects_alive();
    LeaveCriticalSection(&directdraw_lock);
    return alive ? S_FALSE : S_OK;
}
