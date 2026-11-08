/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Q17BAD's case 12 as the probe makes it: the first block of a fresh process
 * heap written 32 bytes past its end, then another allocation. Past the last
 * block lies the heap's unused space, whose header the overrun destroys.
 * Windows 95 ended the process there with status 0xFFFFFFFF, so reaching the
 * ExitProcess below is the failure.
 */

__declspec(dllimport) void *__stdcall GetProcessHeap(void);
__declspec(dllimport) void *__stdcall HeapAlloc(void *hHeap, unsigned long dwFlags,
                                                unsigned long dwBytes);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

#define OVERRUN_WORDS 16

void mainCRTStartup(void)
{
    void *heap = GetProcessHeap();
    unsigned long *block = (unsigned long *) HeapAlloc(heap, 0, 32);
    unsigned long i;

    if (block == 0) {
        ExitProcess(2);
    }
    for (i = 0; i < OVERRUN_WORDS; i++) {
        block[i] = 0x41414141UL;
    }
    HeapAlloc(heap, 0, 32);

    ExitProcess(1);
}
