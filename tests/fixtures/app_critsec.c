/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The TG18 critical section program. Two threads each add APP_CRITSEC_ROUNDS
 * to one counter, reading it, yielding, and writing it back one higher. Only
 * mutual exclusion keeps every addition: without it, the other thread runs
 * between a read and its write, and one of the two additions is lost. The
 * primary thread also enters the section three times over and checks the
 * owner and count the section records, and the worker leaves a section the
 * primary holds, which must change nothing.
 */

#include "app_checks.h"

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                   unsigned long dwStackSize,
                                                   unsigned long(__stdcall *lpStartAddress)(void *),
                                                   void *lpParameter, unsigned long dwCreationFlags,
                                                   unsigned long *lpThreadId);
__declspec(dllimport) unsigned long __stdcall GetCurrentThreadId(void);
__declspec(dllimport) int __stdcall GetExitCodeThread(void *hThread, unsigned long *lpExitCode);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);

/* The layout of the Windows headers, which the program allocates itself. */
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
#define YIELD 0xF005UL

/* The steps of the owner check, each thread waiting for the other's. */
#define STEP_ROUNDS_DONE 1UL
#define STEP_HELD 2UL
#define STEP_LEFT 3UL

static CRITICAL_SECTION section;
static volatile unsigned long counter;
static volatile unsigned long primary_step;
static volatile unsigned long worker_step;

static void yield(void)
{
    unsigned long id = YIELD;

    __asm__ __volatile__("int $0x30" : "+a"(id) : : "ecx", "edx", "memory", "cc");
}

static void add_rounds(void)
{
    unsigned long round;

    for (round = 0; round < APP_CRITSEC_ROUNDS; round++) {
        unsigned long seen;

        EnterCriticalSection(&section);
        seen = counter;
        yield();
        counter = seen + 1;
        LeaveCriticalSection(&section);
        yield();
    }
}

static int is_free(void)
{
    return section.LockCount == -1 && section.RecursionCount == 0 && section.OwningThread == 0;
}

static unsigned long __stdcall worker(void *argument)
{
    unsigned long bits = 0;

    (void) argument;

    add_rounds();
    worker_step = STEP_ROUNDS_DONE;

    while (primary_step < STEP_HELD) {
        yield();
    }

    /* Not the owner: nothing may change, and the primary still holds it after. */
    LeaveCriticalSection(&section);
    worker_step = STEP_LEFT;

    return APP_CHECKS_STATUS(bits | APP_CRITSEC_NOT_OWNER);
}

static unsigned long check_recursion(void)
{
    unsigned long bits = 0;
    unsigned long tid = GetCurrentThreadId();

    EnterCriticalSection(&section);
    EnterCriticalSection(&section);
    EnterCriticalSection(&section);

    if (section.RecursionCount == 3 && section.LockCount == 2) {
        bits |= APP_CRITSEC_RECURSION;
    }

    if (section.OwningThread == tid) {
        bits |= APP_CRITSEC_OWNER;
    }

    primary_step = STEP_HELD;
    while (worker_step < STEP_LEFT) {
        yield();
    }

    if (section.RecursionCount != 3 || section.OwningThread != tid) {
        bits &= ~APP_CRITSEC_OWNER;
    }

    LeaveCriticalSection(&section);
    LeaveCriticalSection(&section);
    if (section.RecursionCount != 1 || section.OwningThread != tid) {
        bits &= ~APP_CRITSEC_RECURSION;
    }

    LeaveCriticalSection(&section);
    if (is_free()) {
        bits |= APP_CRITSEC_FREED;
    }

    return bits;
}

void mainCRTStartup(void)
{
    unsigned long bits = 0;
    unsigned long code = 0;
    void *thread;

    section.LockCount = 0x5A5A;
    section.OwningThread = 0x5A5A;
    InitializeCriticalSection(&section);
    if (is_free()) {
        bits |= APP_CRITSEC_INITIALIZED;
    }

    thread = CreateThread(0, 0, worker, 0, 0, 0);
    if (thread == 0) {
        ExitProcess(0);
    }

    add_rounds();

    /* With the worker still waiting to enter, LockCount would count it too. */
    while (worker_step < STEP_ROUNDS_DONE) {
        yield();
    }

    bits |= check_recursion();

    if (WaitForSingleObject(thread, INFINITE) == 0 && GetExitCodeThread(thread, &code) &&
        APP_CHECKS_HAS_SIGNATURE(code)) {
        bits |= APP_CHECKS_BITS(code);
    }

    if (counter == 2 * APP_CRITSEC_ROUNDS) {
        bits |= APP_CRITSEC_EXCLUSIVE;
    }

    ExitProcess(APP_CHECKS_STATUS(bits));
}
