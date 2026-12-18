/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The shell of a session whose kept registry keeps a screen mode (ADR-405):
 * init made it before it started this, so the screen is WIDTH by HEIGHT; a
 * mode the display cannot show leaves the boot's. It answers 0 when the
 * screen is, 1 when it is not.
 */

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) int __stdcall GetSystemMetrics(int nIndex);

#define SM_CXSCREEN 0
#define SM_CYSCREEN 1

void mainCRTStartup(void)
{
    ExitProcess(GetSystemMetrics(SM_CXSCREEN) == WIDTH && GetSystemMetrics(SM_CYSCREEN) == HEIGHT
                    ? 0
                    : 1);
}
