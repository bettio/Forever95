/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * a different compiler for a different target and keeps the Windows spelling
 * of the API it calls.
 *
 * The milestone this serves asks for a program that imports ExitProcess and
 * nothing else, so that a failure can only be the loader, the calling
 * convention, the control transfer or the termination.
 */

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

void mainCRTStartup(void)
{
    ExitProcess(42);
}
