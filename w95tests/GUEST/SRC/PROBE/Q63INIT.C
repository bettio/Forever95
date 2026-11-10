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
 * A program Q63PROC starts but which cannot run: it imports Q63DLL, whose
 * DllMain refuses to attach, and a copy of it in a directory without Q63DLL
 * is missing a DLL instead. Were it ever to run, it would exit with 63.
 */

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

__declspec(dllimport) DWORD WINAPI Q63DllAnswer(void);

void w95t_entry(void)
{
    ExitProcess(Q63DllAnswer());
}
