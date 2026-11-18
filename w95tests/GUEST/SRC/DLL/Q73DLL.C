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
 * Q73LOAD's DLL. Q73LOAD copies it into several directories and loads it, or
 * has Q73IMP import it, to see which copy Windows 95 takes; it answers the
 * handle it was given, so whoever loaded it can ask GetModuleFileNameA which
 * file that was.
 */

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

static HINSTANCE q73dll_self;

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved)
{
    (void) reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        q73dll_self = instance;
    }
    return TRUE;
}

HINSTANCE WINAPI Q73DllSelf(void)
{
    return q73dll_self;
}
