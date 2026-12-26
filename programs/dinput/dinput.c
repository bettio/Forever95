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
 * DINPUT.DLL, ours: programs look for it to learn which DirectX there is, and
 * take their keys and pointer from Windows. DirectInput itself is not built,
 * and says so (ADR-251).
 *
 * Introduced in DirectX 3; not in Windows 95.
 */

#include "win32.h"

#include "dll_stub.h"
#include "ole.h"

#define DIERR_GENERIC E_FAIL

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, void *reserved)
{
    (void) instance;
    (void) reason;
    (void) reserved;

    return TRUE;
}

HRESULT WINAPI DirectInputCreateA(DLL_STUB_PARAMETERS_4)
{
    static unsigned char said;

    (void) a1;
    (void) a2;
    (void) a3;
    (void) a4;
    dll_stub_said("DINPUT!DirectInputCreateA", &said);

    return DIERR_GENERIC;
}
