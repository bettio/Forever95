/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime, so it neither calls the CRT nor uses any
 * construct that makes the compiler emit a runtime helper.
 */

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

/* Counts process attach, and on process detach writes a marker through a
 * pointer the caller armed. The pointer lives in the EXE, which outlives the
 * DLL, so detach is observable after FreeLibrary returns. */

static DWORD d06_attach_count;
static DWORD *d06_detach_flag;

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved)
{
    (void) instance;
    (void) reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        d06_attach_count++;
    } else if (reason == DLL_PROCESS_DETACH) {
        if (d06_detach_flag != NULL) {
            *d06_detach_flag = 0xDE7AC4ED;
        }
    }
    return TRUE;
}

DWORD WINAPI D06GetAttach(void)
{
    return d06_attach_count;
}

void WINAPI D06ArmDetach(DWORD *flag)
{
    d06_detach_flag = flag;
}
