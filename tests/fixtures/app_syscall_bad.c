/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A program that raises the syscall gate itself with an ID nothing answers
 * to, which no thunk would ever do. BAD_SYSCALL_ID is given by the build:
 * one past the end of KERNEL32's namespace in one variant, the first ID of
 * USER32's, which has no functions yet, in another. Either way the kernel
 * has to stop the program rather than call through a slot it never checked.
 * The third is the return from a call the kernel makes into the program,
 * made when there is no such call to return from.
 *
 * ExitProcess is imported so that surviving the call is visible: exiting
 * normally would mean the gate returned.
 */

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

void mainCRTStartup(void)
{
    __asm__ __volatile__("int $0x30" : : "a"(BAD_SYSCALL_ID) : "ecx", "edx", "memory");

    ExitProcess(0);
}
