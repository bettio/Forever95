/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Four threads that want one critical section all the time, with every quantum
 * cut to a fraction of a tick by the suite. Nothing here gives the processor
 * away: a thread is stopped wherever it happens to be, most often inside, where
 * it does some work, and now and then between two instructions of Enter's or
 * Leave's own. Two inside at once would see each other, or lose one of the
 * additions they make.
 */

#include "app_checks.h"

__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                   unsigned long dwStackSize,
                                                   unsigned long(__stdcall *lpStartAddress)(void *),
                                                   void *lpParameter, unsigned long dwCreationFlags,
                                                   unsigned long *lpThreadId);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);

typedef struct
{
    void *DebugInfo;
    long LockCount;
    long RecursionCount;
    unsigned long OwningThread;
    void *LockSemaphore;
    unsigned long SpinCount;
} CRITICAL_SECTION;

__declspec(dllimport) void __stdcall InitializeCriticalSection(CRITICAL_SECTION *lpCriticalSection);
__declspec(dllimport) void __stdcall EnterCriticalSection(CRITICAL_SECTION *lpCriticalSection);
__declspec(dllimport) void __stdcall LeaveCriticalSection(CRITICAL_SECTION *lpCriticalSection);

#define INFINITE 0xFFFFFFFFUL
#define THREADS 4
#define ROUNDS 30000UL
/* Work inside, so that a thread is there about half of its time. */
#define INSIDE 12UL
/* One round in so many enters it a second time. */
#define AGAIN 5UL

static CRITICAL_SECTION section;
static volatile unsigned long inside;
static volatile unsigned long met;
static volatile unsigned long counter;

static unsigned long __stdcall fighter(void *argument)
{
    (void) argument;

    for (unsigned long round = 0; round < ROUNDS; round++) {
        unsigned long seen;

        EnterCriticalSection(&section);
        if (inside != 0) {
            met = 1;
        }
        inside = 1;
        seen = counter;
        if (round % AGAIN == 0) {
            EnterCriticalSection(&section);
            LeaveCriticalSection(&section);
        }
        for (volatile unsigned long work = 0; work < INSIDE; work++) {
        }
        counter = seen + 1;
        inside = 0;
        LeaveCriticalSection(&section);
    }

    return 0;
}

void mainCRTStartup(void)
{
    unsigned long bits = 0;
    unsigned long id;
    void *threads[THREADS - 1];
    int started = 1;

    InitializeCriticalSection(&section);
    for (int i = 0; i < THREADS - 1; i++) {
        threads[i] = CreateThread(0, 0, fighter, 0, 0, &id);
        started = started && threads[i] != 0;
    }
    (void) fighter(0);
    for (int i = 0; started && i < THREADS - 1; i++) {
        started = WaitForSingleObject(threads[i], INFINITE) == 0;
    }
    if (started && !met) {
        bits |= APP_CRITSEC_FOUGHT_ALONE;
    }
    if (started && counter == THREADS * ROUNDS) {
        bits |= APP_CRITSEC_FOUGHT_COUNTED;
    }

    ExitProcess(APP_CHECKS_STATUS(bits));
}
