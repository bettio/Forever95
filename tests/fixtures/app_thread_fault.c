/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The TG18 bad thread. The primary thread starts a worker and waits for it;
 * the worker takes a few turns, so that another process's threads run in
 * between, and then writes to APP_THREAD_FAULT_ADDRESS, the kernel's own
 * image as the kernel reaches it through its direct map. The write must
 * fault, end this process and nothing else, and leave the bytes unchanged.
 */

#include "app_checks.h"

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                   unsigned long dwStackSize,
                                                   unsigned long(__stdcall *lpStartAddress)(void *),
                                                   void *lpParameter, unsigned long dwCreationFlags,
                                                   unsigned long *lpThreadId);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);

#define INFINITE 0xFFFFFFFFUL
#define YIELD 0xF005UL

#define TURNS_BEFORE_FAULT 4UL

static void yield(void)
{
    unsigned long id = YIELD;

    __asm__ __volatile__("int $0x30" : "+a"(id) : : "ecx", "edx", "memory", "cc");
}

static unsigned long __stdcall worker(void *argument)
{
    unsigned long turn;

    (void) argument;

    for (turn = 0; turn < TURNS_BEFORE_FAULT; turn++) {
        yield();
    }

    /* In assembly, so that no compiler can decide what a store to there means. */
    __asm__ __volatile__("movl %0, (%1)" : : "r"(APP_THREAD_FAULT_VALUE),
                         "r"(APP_THREAD_FAULT_ADDRESS) : "memory");

    return 0;
}

void mainCRTStartup(void)
{
    void *thread = CreateThread(0, 0, worker, 0, 0, 0);

    if (thread != 0) {
        WaitForSingleObject(thread, INFINITE);
    }

    ExitProcess(0);
}
