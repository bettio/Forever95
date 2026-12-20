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
 * DSOUND.DLL's exports (ADR-484, ADR-494). With no wave device they answer as
 * DirectX 3's own do: how many wave devices there are is asked of WINMM before
 * one is listed or opened. With the device they list and open it as DirectX 6
 * did on the reference's Sound Blaster 16 (Q106DSND).
 */

#include "directsound.h"
#include "dll_stub.h"

#define WAVE_NAME_BYTES 32

/* WAVEOUTCAPSA, as far as its name. */
typedef struct
{
    WORD wMid;
    WORD wPid;
    DWORD vDriverVersion;
    char szPname[WAVE_NAME_BYTES];
    DWORD dwFormats;
    WORD wChannels;
    WORD wReserved1;
    DWORD dwSupport;
} WaveOutCaps;

__declspec(dllimport) UINT WINAPI waveOutGetNumDevs(void);
__declspec(dllimport) UINT WINAPI waveOutGetDevCapsA(UINT uDeviceID, WaveOutCaps *pwoc, UINT cbwoc);

CRITICAL_SECTION directsound_lock;
HANDLE directsound_heap;

/* The GUID DirectX 6 listed the reference's card under (Q106DSND). */
static const GUID device_guid = {
    0x3D0B92C0UL, 0xABFC, 0x11CE, {0xA3, 0xB3, 0x00, 0xAA, 0x00, 0x4A, 0x9F, 0x0C}};

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, void *reserved)
{
    (void) instance;
    (void) reserved;

    if (reason == DLL_PROCESS_ATTACH) {
        directsound_heap = HeapCreate(0, 0x10000UL, 0);
        if (directsound_heap == NULL) {
            return FALSE;
        }
        InitializeCriticalSection(&directsound_lock);
    } else if (reason == DLL_PROCESS_DETACH) {
        DeleteCriticalSection(&directsound_lock);
        HeapDestroy(directsound_heap);
    }
    return TRUE;
}

BOOL directsound_same_guid(const GUID *a, const GUID *b)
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

BOOL directsound_device_present(void)
{
    return waveOutGetNumDevs() != 0;
}

/*
 * NULL is written out before anything else is refused, and an outer unknown is
 * refused before a device is looked for: with none, DSERR_NODRIVER, whatever
 * the GUID (PROVISIONAL). With the device, DirectX 6 opened it with no GUID or
 * the one it listed, and found nothing under any other.
 */
HRESULT WINAPI DirectSoundCreate(GUID *lpGuid, IDirectSound **ppDS, IUnknown *pUnkOuter)
{
    if (ppDS == NULL) {
        return DSERR_INVALIDPARAM;
    }
    *ppDS = NULL;
    if (pUnkOuter != NULL) {
        return DSERR_NOAGGREGATION;
    }
    if (!directsound_device_present()) {
        return DSERR_NODRIVER;
    }
    if (lpGuid != NULL && !directsound_same_guid(lpGuid, &device_guid)) {
        return DSERR_NODRIVER;
    }
    return directsound_object_make(ppDS);
}

/*
 * The primary sound driver first, with no GUID and no module, then the
 * device, under the name WINMM gives the card; a callback that answers FALSE
 * ends the list. With no wave device DirectX 3 calls back nothing.
 * PROVISIONAL: the device's module, which DirectX 6 gave as the card's VxD.
 */
HRESULT WINAPI DirectSoundEnumerateA(LPDSENUMCALLBACKA lpDSEnumCallback, void *lpContext)
{
    char primary[] = "Primary Sound Driver";
    char module[] = "";
    WaveOutCaps caps;
    GUID guid = device_guid;

    if (lpDSEnumCallback == NULL) {
        return DSERR_INVALIDPARAM;
    }
    if (!directsound_device_present()) {
        return DS_OK;
    }
    if (!lpDSEnumCallback(NULL, primary, module, lpContext)) {
        return DS_OK;
    }
    for (DWORD index = 0; index < sizeof(caps); index++) {
        ((BYTE *) &caps)[index] = 0;
    }
    if (waveOutGetDevCapsA(0, &caps, sizeof(caps)) != 0) {
        return DS_OK;
    }
    caps.szPname[WAVE_NAME_BYTES - 1] = '\0';
    lpDSEnumCallback(&guid, caps.szPname, module, lpContext);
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

/* COM's way to an object, CoCreateInstance's, is not built. */
HRESULT WINAPI DllGetClassObject(DLL_STUB_PARAMETERS_3)
{
    static unsigned char said;

    dll_stub_said("DSOUND!DllGetClassObject", &said);
    return CLASS_E_CLASSNOTAVAILABLE;
}
