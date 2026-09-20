/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A program that hands GetStartupInfoA a null block, which the API contract
 * calls an application fault. Paging is off, so nothing stops the write from
 * succeeding at address zero: the kernel has to refuse, and this is what asks
 * it to.
 *
 * It imports ExitProcess as well, so that the run can be told apart from a
 * successful one. Terminating normally here would mean the null block was
 * accepted.
 */

__declspec(dllimport) void __stdcall GetStartupInfoA(void *lpStartupInfo);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

void mainCRTStartup(void)
{
    GetStartupInfoA(0);

    ExitProcess(0);
}
