/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * a different compiler for a different target and keeps the Windows spelling
 * of the API it calls.
 *
 * A program whose only import has no body yet, so that resolving a name and
 * implementing it stay visibly separate. It imports nothing else, not even
 * ExitProcess: a program that cannot terminate itself cannot produce an exit
 * code, so any APP_EXIT: at all means the call it makes was not trapped.
 */

__declspec(dllimport) void *__stdcall VirtualAlloc(void *lpAddress, unsigned long dwSize,
                                                   unsigned long dwAllocationType,
                                                   unsigned long dwProtect);

#define MEM_COMMIT 0x1000
#define PAGE_READWRITE 0x04

/* Volatile, so the call cannot be discarded as having no observable effect. */
void *volatile reservation;

void mainCRTStartup(void)
{
    reservation = VirtualAlloc(0, 4096, MEM_COMMIT, PAGE_READWRITE);
}
