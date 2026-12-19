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
 * DSOUND.DLL's exports (ADR-484), meant to answer as DirectX 3's own do on a
 * machine with no wave device: how many there are is asked of WINMM before one
 * is listed or opened. With a device, what DirectX 3 would list and open is
 * not built yet: the answers stay the same, and DLL_STUB: says so once.
 */

#include "dsound.h"
#include "dll_stub.h"

__declspec(dllimport) UINT WINAPI waveOutGetNumDevs(void);

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, void *reserved)
{
    (void) instance;
    (void) reason;
    (void) reserved;

    return TRUE;
}

/*
 * NULL is written out before anything else is refused, and an outer unknown is
 * refused before a device is looked for: with none, DSERR_NODRIVER, whatever
 * the GUID (PROVISIONAL).
 */
HRESULT WINAPI DirectSoundCreate(GUID *lpGuid, IDirectSound **ppDS, IUnknown *pUnkOuter)
{
    static unsigned char said;

    (void) lpGuid;

    if (ppDS == NULL) {
        return DSERR_INVALIDPARAM;
    }
    *ppDS = NULL;
    if (pUnkOuter != NULL) {
        return DSERR_NOAGGREGATION;
    }
    if (waveOutGetNumDevs() != 0) {
        dll_stub_said("DSOUND!DirectSoundCreate", &said);
    }
    return DSERR_NODRIVER;
}

/*
 * DirectX 3 calls back for the primary sound driver, then for each device,
 * only when WINMM has a wave device; with none it calls back nothing.
 */
HRESULT WINAPI DirectSoundEnumerateA(LPDSENUMCALLBACKA lpDSEnumCallback, void *lpContext)
{
    static unsigned char said;

    (void) lpContext;

    if (lpDSEnumCallback == NULL) {
        return DSERR_INVALIDPARAM;
    }
    if (waveOutGetNumDevs() != 0) {
        dll_stub_said("DSOUND!DirectSoundEnumerateA", &said);
    }
    return DS_OK;
}

/* DirectX 3 has no wide enumeration on Windows 95. */
HRESULT WINAPI DirectSoundEnumerateW(LPDSENUMCALLBACKW lpDSEnumCallback, void *lpContext)
{
    (void) lpContext;

    return lpDSEnumCallback == NULL ? DSERR_INVALIDPARAM : E_NOTIMPL;
}

/* DirectX 3's DSOUND.DLL never lets itself be unloaded. */
HRESULT WINAPI DllCanUnloadNow(void)
{
    return S_FALSE;
}

/* COM's way to an object, CoCreateInstance's, comes with the device. */
HRESULT WINAPI DllGetClassObject(DLL_STUB_PARAMETERS_3)
{
    static unsigned char said;

    dll_stub_said("DSOUND!DllGetClassObject", &said);
    return CLASS_E_CLASSNOTAVAILABLE;
}
