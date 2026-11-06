/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * DebugBreak with no debugger and no handler: the breakpoint is the program's
 * own unhandled exception, as Q42SYS's third child met it on Windows 95, so
 * reaching the ExitProcess below is the failure.
 */

__declspec(dllimport) void __stdcall DebugBreak(void);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

void mainCRTStartup(void)
{
    DebugBreak();

    ExitProcess(1);
}
