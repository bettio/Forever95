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
 * DPLAYX.DLL, ours: DirectPlay with no way to play over a network, at
 * DirectX's ordinals. It lists no provider, and makes neither a session nor a
 * lobby, which it says (ADR-251). PROVISIONAL: no probe has asked DirectX's.
 *
 * Introduced in DirectX 3; not in Windows 95.
 */

#include "win32.h"

#include "dll_stub.h"
#include "ole.h"

#define DP_OK ((HRESULT) 0)
#define DPERR_INVALIDPARAMS E_INVALIDARG
#define DPERR_UNAVAILABLE ((HRESULT) 0x887700FAUL)

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, void *reserved)
{
    (void) instance;
    (void) reason;
    (void) reserved;

    return TRUE;
}

/* Every provider there is: none, so the program's function is not called. */
HRESULT WINAPI DirectPlayEnumerateA(void *lpEnumDPCallback, void *lpContext)
{
    (void) lpContext;

    return lpEnumDPCallback != 0 ? DP_OK : DPERR_INVALIDPARAMS;
}

/* DirectPlay 1's name for the same. */
HRESULT WINAPI DirectPlayEnumerate(void *lpEnumDPCallback, void *lpContext)
{
    return DirectPlayEnumerateA(lpEnumDPCallback, lpContext);
}

HRESULT WINAPI DirectPlayCreate(DLL_STUB_PARAMETERS_3)
{
    static unsigned char said;

    (void) a1;
    (void) a2;
    (void) a3;
    dll_stub_said("DPLAYX!DirectPlayCreate", &said);

    return DPERR_UNAVAILABLE;
}

HRESULT WINAPI DirectPlayLobbyCreateA(DLL_STUB_PARAMETERS_5)
{
    static unsigned char said;

    (void) a1;
    (void) a2;
    (void) a3;
    (void) a4;
    (void) a5;
    dll_stub_said("DPLAYX!DirectPlayLobbyCreateA", &said);

    return DPERR_UNAVAILABLE;
}
