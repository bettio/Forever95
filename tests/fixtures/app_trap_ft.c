/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * FT_Thunk, the call a flat thunk makes into its 16-bit target, which ends
 * the program here: there is no 16-bit code to call (ADR-165).
 */

__declspec(dllimport) void __stdcall FT_Thunk(void);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

void mainCRTStartup(void)
{
    FT_Thunk();
    ExitProcess(1);
}
