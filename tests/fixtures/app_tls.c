/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The TG18 TLS program. The primary thread takes two slots and stores its own
 * values in them, then starts a worker, which must find both slots at zero
 * and stores values of its own. Each thread then takes APP_TLS_ROUNDS turns,
 * yielding and spinning until the timer has ticked, and checks after each
 * that its slots still hold its own values. With both threads' values in a
 * slot, the primary gives the slot back and takes it again, and both threads
 * must read zero there. Last come the refusals, the last error a stored zero
 * leaves, and the slots running out.
 */

#include "app_checks.h"

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                   unsigned long dwStackSize,
                                                   unsigned long(__stdcall *lpStartAddress)(void *),
                                                   void *lpParameter, unsigned long dwCreationFlags,
                                                   unsigned long *lpThreadId);
__declspec(dllimport) int __stdcall GetExitCodeThread(void *hThread, unsigned long *lpExitCode);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) unsigned long __stdcall TlsAlloc(void);
__declspec(dllimport) int __stdcall TlsFree(unsigned long dwTlsIndex);
__declspec(dllimport) void *__stdcall TlsGetValue(unsigned long dwTlsIndex);
__declspec(dllimport) int __stdcall TlsSetValue(unsigned long dwTlsIndex, void *lpTlsValue);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define INFINITE 0xFFFFFFFFUL
#define TLS_OUT_OF_INDEXES 0xFFFFFFFFUL
#define ERROR_INVALID_PARAMETER 87UL

#define YIELD 0xF005UL
#define TICKS 0xF007UL

/* Any value but zero, so a failed read cannot pass for a clean last error. */
#define STALE_ERROR 1234UL
/* What is put into a slot that nobody was given. */
#define UNALLOCATED 0x3CA5UL

#define PRIMARY_FIRST 0x11111111UL
#define PRIMARY_SECOND 0x22222222UL
#define WORKER_FIRST 0xAAAAAAAAUL
#define WORKER_SECOND 0xBBBBBBBBUL

/* The steps the two threads take together, each waiting for the other's. */
#define STEP_STORED 1UL
#define STEP_TURNS_DONE 2UL
#define STEP_REALLOCATED 3UL
#define STEP_READ_AGAIN 4UL

static volatile unsigned long first_slot;
static volatile unsigned long second_slot;
static volatile unsigned long worker_step;
static volatile unsigned long primary_step;

static void yield(void)
{
    unsigned long id = YIELD;

    __asm__ __volatile__("int $0x30" : "+a"(id) : : "ecx", "edx", "memory", "cc");
}

static unsigned long ticks(void)
{
    unsigned long count = TICKS;

    __asm__ __volatile__("int $0x30" : "+a"(count) : : "ecx", "edx", "memory", "cc");

    return count;
}

static int holds(unsigned long first, unsigned long second)
{
    return (unsigned long) TlsGetValue(first_slot) == first &&
           (unsigned long) TlsGetValue(second_slot) == second;
}

/* A yield, then a spin the timer has to end, so the other thread can run either way. */
static int keep_values(unsigned long first, unsigned long second)
{
    unsigned long round;
    int kept = 1;

    for (round = 0; round < APP_TLS_ROUNDS; round++) {
        unsigned long start = ticks();

        yield();
        while (ticks() == start) {
        }

        if (!holds(first, second)) {
            kept = 0;
        }
    }

    return kept;
}

static void wait_for(volatile unsigned long *step, unsigned long value)
{
    while (*step < value) {
        yield();
    }
}

static unsigned long __stdcall worker(void *argument)
{
    unsigned long bits = 0;

    (void) argument;

    if (holds(0, 0)) {
        bits |= APP_TLS_NEW_THREAD_ZERO;
    }

    TlsSetValue(first_slot, (void *) WORKER_FIRST);
    TlsSetValue(second_slot, (void *) WORKER_SECOND);
    worker_step = STEP_STORED;

    if (keep_values(WORKER_FIRST, WORKER_SECOND)) {
        bits |= APP_TLS_PER_THREAD;
    }

    worker_step = STEP_TURNS_DONE;
    wait_for(&primary_step, STEP_REALLOCATED);

    if ((unsigned long) TlsGetValue(second_slot) == 0) {
        bits |= APP_TLS_REALLOC_ZERO;
    }

    worker_step = STEP_READ_AGAIN;

    return APP_CHECKS_STATUS(bits);
}

/* Windows 95 takes any slot that there is, given out or not (Q135). */
static unsigned long check_refusals(void)
{
    unsigned long bits = 0;
    unsigned long unused = APP_TLS_SLOTS - 1;

    if (TlsGetValue(APP_TLS_SLOTS) == 0 && GetLastError() == ERROR_INVALID_PARAMETER &&
        !TlsSetValue(APP_TLS_SLOTS, (void *) 1) && GetLastError() == ERROR_INVALID_PARAMETER &&
        !TlsFree(unused) && GetLastError() == ERROR_INVALID_PARAMETER) {
        bits |= APP_TLS_BAD_INDEX;
    }

    SetLastError(STALE_ERROR);
    if (TlsSetValue(unused, (void *) UNALLOCATED) && GetLastError() == STALE_ERROR &&
        (unsigned long) TlsGetValue(unused) == UNALLOCATED && GetLastError() == 0) {
        bits |= APP_TLS_ANY_SLOT;
    }

    TlsSetValue(first_slot, 0);
    SetLastError(STALE_ERROR);
    if (TlsGetValue(first_slot) == 0 && GetLastError() == 0) {
        bits |= APP_TLS_LAST_ERROR;
    }

    return bits;
}

/*
 * Every slot but the two already held, and then not one more. The last still
 * has what was put into it when nobody had it.
 */
static unsigned long check_exhaustion(void)
{
    unsigned long taken = 0;

    while (TlsAlloc() != TLS_OUT_OF_INDEXES) {
        taken++;
        if (taken > APP_TLS_SLOTS) {
            return 0;
        }
    }

    return taken == APP_TLS_SLOTS - 2 &&
                   (unsigned long) TlsGetValue(APP_TLS_SLOTS - 1) == UNALLOCATED
               ? APP_TLS_EXHAUSTED
               : 0;
}

void mainCRTStartup(void)
{
    unsigned long bits = 0;
    unsigned long code = 0;
    int kept;
    int reallocated;
    void *thread;

    first_slot = TlsAlloc();
    second_slot = TlsAlloc();

    if (first_slot != TLS_OUT_OF_INDEXES && second_slot != TLS_OUT_OF_INDEXES &&
        first_slot != second_slot && holds(0, 0)) {
        bits |= APP_TLS_ALLOCATED;
    }

    TlsSetValue(first_slot, (void *) PRIMARY_FIRST);
    TlsSetValue(second_slot, (void *) PRIMARY_SECOND);

    thread = CreateThread(0, 0, worker, 0, 0, 0);
    if (thread == 0) {
        ExitProcess(0);
    }

    wait_for(&worker_step, STEP_STORED);
    kept = keep_values(PRIMARY_FIRST, PRIMARY_SECOND);
    wait_for(&worker_step, STEP_TURNS_DONE);

    reallocated = TlsFree(second_slot) && TlsAlloc() == second_slot &&
                  (unsigned long) TlsGetValue(second_slot) == 0;
    primary_step = STEP_REALLOCATED;
    wait_for(&worker_step, STEP_READ_AGAIN);

    bits |= check_refusals();
    bits |= check_exhaustion();

    /* The worker's bits count only where the primary thread saw the same. */
    if (WaitForSingleObject(thread, INFINITE) == 0 && GetExitCodeThread(thread, &code) &&
        APP_CHECKS_HAS_SIGNATURE(code)) {
        bits |= APP_CHECKS_BITS(code);
    }

    if (!kept) {
        bits &= ~APP_TLS_PER_THREAD;
    }

    if (!reallocated) {
        bits &= ~APP_TLS_REALLOC_ZERO;
    }

    ExitProcess(APP_CHECKS_STATUS(bits));
}
