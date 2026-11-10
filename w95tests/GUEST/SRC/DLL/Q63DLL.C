/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime.
 */

/*
 * Q63PROC's DLL, which refuses to be attached: its DllMain answers FALSE for
 * DLL_PROCESS_ATTACH, so Q63INIT, which imports it, can never start. Q63PROC
 * starts Q63INIT to see what CreateProcessA answers for such a program, and
 * names this DLL as a program to see what it answers for that.
 */

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

DWORD WINAPI Q63DllAnswer(void)
{
    return 63;
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved)
{
    (void) instance;
    (void) reserved;
    return reason == DLL_PROCESS_ATTACH ? FALSE : TRUE;
}
