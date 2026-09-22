/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A program that hands GetStartupInfoA a block inside the kernel's own image,
 * at 1 MiB. The pointer is not null, so only a check of what the program
 * could itself write refuses it; without one, the kernel would fill in
 * sixty-eight bytes of its own code on the program's behalf.
 *
 * It imports ExitProcess as well, so that the run can be told apart from a
 * successful one.
 */

__declspec(dllimport) void __stdcall GetStartupInfoA(void *lpStartupInfo);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

#define KERNEL_IMAGE ((void *) 0x00100000)

void mainCRTStartup(void)
{
    GetStartupInfoA(KERNEL_IMAGE);

    ExitProcess(0);
}
