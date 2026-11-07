/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "kernel32.h"

#include "process.h"

/*
 * The flat thunks between a 32-bit DLL and its 16-bit half (ADR-165). There is
 * no Win16 here, so no 16-bit DLL ever loads and no 16:16 pointer names
 * anything. A 32-bit DLL with a 16-bit half connects to it in its DllMain and
 * fails to attach when that fails; it is let attach here, as on a Windows 95
 * where the 16-bit half loaded and matched, so that its 32-bit code, which is
 * all a 32-bit program uses, runs. What would cross into 16-bit code is never
 * reached that way.
 */

#define DLL_PROCESS_ATTACH 1U

/* The first four bytes of a thunk compiler's 32-bit data: 32-to-16, or 16-to-32. */
#define THUNK_MAGIC_LS 0x3130534CU /* "LS01" */
#define THUNK_MAGIC_SL 0x31304C53U /* "SL01" */

/*
 * Only an attach connects anything, and only a thunk's own data is accepted.
 * Data that cannot be read is refused with 0, and a thunk connected answers 1.
 * Detaching, and a thread's comings and goings, answer 1 having read nothing.
 * All of it is PROVISIONAL.
 */
BOOL WINAPI k32_ThunkConnect32(DWORD pThunkData, const char *pszThunkFun16, const char *pszDll16,
                               const char *pszDll32, DWORD hInst32, DWORD dwReason)
{
    uint32_t magic;

    (void) pszThunkFun16;
    (void) pszDll16;
    (void) pszDll32;
    (void) hInst32;

    if (dwReason != DLL_PROCESS_ATTACH) {
        return TRUE;
    }
    if (!process_copy_in(&magic, (const void *) (uintptr_t) pThunkData, sizeof(magic))) {
        return FALSE;
    }

    return magic == THUNK_MAGIC_LS || magic == THUNK_MAGIC_SL ? TRUE : FALSE;
}

/*
 * A 16:16 pointer with selector 0 is its offset, as Windows 95's MapSLFix
 * gives back; any other selector is one no 16-bit code ever made here, which
 * it answers with 0, as it answers an invalid selector. No last error is set.
 */
DWORD WINAPI k32_MapSLFix(DWORD sptr)
{
    return (sptr >> 16) == 0 ? sptr : 0;
}
