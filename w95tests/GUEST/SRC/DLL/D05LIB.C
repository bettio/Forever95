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

/* A writable global exported as data through the .DEF file's DATA keyword. */
DWORD D05Value = 0x0D05DA7A;

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID reserved)
{
    (void) instance;
    (void) reason;
    (void) reserved;
    return TRUE;
}
