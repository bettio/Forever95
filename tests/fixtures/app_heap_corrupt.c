/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Q17BAD's case 12: a block written past its end, over the next block's
 * header, then another allocation. Windows 95 ended the process there with
 * status 0xFFFFFFFF, so reaching the ExitProcess below is the failure.
 */

__declspec(dllimport) void *__stdcall GetProcessHeap(void);
__declspec(dllimport) void *__stdcall HeapAlloc(void *hHeap, unsigned long dwFlags,
                                                unsigned long dwBytes);
__declspec(dllimport) int __stdcall HeapFree(void *hHeap, unsigned long dwFlags, void *lpMem);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);

#define OVERRUN_WORDS 16

void mainCRTStartup(void)
{
    void *heap = GetProcessHeap();
    unsigned long *block = (unsigned long *) HeapAlloc(heap, 0, 32);
    unsigned long *next = (unsigned long *) HeapAlloc(heap, 0, 32);
    unsigned long i;

    if (block == 0 || next == 0) {
        ExitProcess(2);
    }

    /* The walk has to meet the damage: a free block first sends it past. */
    HeapFree(heap, 0, block);
    block = (unsigned long *) HeapAlloc(heap, 0, 16);
    for (i = 0; i < OVERRUN_WORDS; i++) {
        block[i] = 0x41414141UL;
    }
    HeapAlloc(heap, 0, 64);

    ExitProcess(1);
}
