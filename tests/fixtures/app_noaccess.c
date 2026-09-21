/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * a different compiler for a different target and keeps the Windows spelling
 * of the API it calls.
 *
 * Commits a page with no access and reads it. The page is committed and not
 * present, so the read faults, even at ring 0: this is the one protection an
 * 80386 enforces against the kernel as well (ADR-055). Nothing after the read
 * may run.
 */

__declspec(dllimport) void *__stdcall VirtualAlloc(void *lpAddress, unsigned long dwSize,
                                                   unsigned long flAllocationType,
                                                   unsigned long flProtect);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

#define MEM_COMMIT 0x00001000
#define MEM_RESERVE 0x00002000
#define PAGE_NOACCESS 0x01

void mainCRTStartup(void)
{
    volatile unsigned long *page = (volatile unsigned long *) VirtualAlloc(
        0, 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_NOACCESS);

    if (page == 0) {
        ExitProcess(1);
    }

    ExitProcess((unsigned int) page[0]);
}
