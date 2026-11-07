/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * FreeLibrary16, imported as Windows 95's KERNEL32 #36 as COMCTL32 imports
 * it, which has no name there. No 16-bit module ever loads here, so there is
 * nothing it could free, and it ends the program (ADR-165).
 */

__declspec(dllimport) void __stdcall FreeLibrary16(unsigned short hInstance16);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

void mainCRTStartup(void)
{
    FreeLibrary16(0x1234);
    ExitProcess(1);
}
