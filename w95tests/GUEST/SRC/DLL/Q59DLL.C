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

/*
 * Q59X87's DLL: what the x87 unit holds when Windows 95 calls a statically
 * imported DLL's DllMain for DLL_PROCESS_ATTACH, before the program's own
 * entry runs, and for the first DLL_THREAD_ATTACH, which a new thread runs
 * before its start routine. It only records; Q59X87 asks for the values and
 * prints them.
 */

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#define Q59DLL_CONTROL 0
#define Q59DLL_STATUS 1
#define Q59DLL_TAG 2
#define Q59DLL_ATTACHES 3
#define Q59DLL_THREAD_CONTROL 4
#define Q59DLL_THREAD_STATUS 5
#define Q59DLL_THREADS 6

static WORD q59dll_control;
static WORD q59dll_status;
static WORD q59dll_tag;
static DWORD q59dll_attaches;
static WORD q59dll_thread_control;
static WORD q59dll_thread_status;
static DWORD q59dll_threads;

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved)
{
    WORD control;
    WORD status;
    DWORD environment[7];

    /* Read before anything else can touch the unit. FNSTENV masks every
     * exception afterwards, so the control word goes back as it was. */
    __asm {
        fnstcw word ptr control
        fnstsw word ptr status
        fnstenv environment
        fldcw word ptr control
    }
    (void) instance;
    (void) reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        q59dll_control = control;
        q59dll_status = status;
        q59dll_tag = (WORD) (environment[2] & 0xFFFF);
        q59dll_attaches++;
    } else if (reason == DLL_THREAD_ATTACH) {
        if (q59dll_threads == 0) {
            q59dll_thread_control = control;
            q59dll_thread_status = status;
        }
        q59dll_threads++;
    }
    return TRUE;
}

DWORD WINAPI Q59DllState(DWORD which)
{
    switch (which) {
    case Q59DLL_CONTROL:
        return q59dll_control;
    case Q59DLL_STATUS:
        return q59dll_status;
    case Q59DLL_TAG:
        return q59dll_tag;
    case Q59DLL_ATTACHES:
        return q59dll_attaches;
    case Q59DLL_THREAD_CONTROL:
        return q59dll_thread_control;
    case Q59DLL_THREAD_STATUS:
        return q59dll_thread_status;
    case Q59DLL_THREADS:
        return q59dll_threads;
    default:
        return 0xFFFFFFFF;
    }
}
