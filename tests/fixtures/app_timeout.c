/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The TG18 timed wait program. Its first worker waits on its own handle,
 * which never ends a wait but a timed one, so once the primary thread waits
 * APP_TIMEOUT_MILLISECONDS for that worker, both threads are blocked and
 * only the timer can end the primary's wait. The primary checks that it got
 * WAIT_TIMEOUT, no sooner than the ticks the timeout rounds up to, with the
 * worker still active. A second worker returns after a few turns and is
 * waited for with a long timeout, which it beats. ExitProcess ends the first
 * worker, still blocked.
 *
 * Then Sleep: with the first worker still blocked, a sleep only the timer can
 * end lasts at least the ticks it rounds up to, and GetTickCount moves by
 * ten milliseconds a tick with it. Sleep(0) returns. Two more workers sleep
 * for different times and note the order they woke in: the shorter first.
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
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned long __stdcall GetTickCount(void);

#define STILL_ACTIVE 0x00000103UL
#define WAIT_OBJECT_0 0x00000000UL
#define WAIT_TIMEOUT 0x00000102UL
#define INFINITE 0xFFFFFFFFUL

#define YIELD 0xF005UL
#define TICKS 0xF007UL

/* Long enough that only a broken wait could reach it: 100 seconds. */
#define LONG_TIMEOUT 100000UL
#define LONG_TIMEOUT_TICKS 10000UL

#define SECOND_WORKER_TURNS 4UL
#define SECOND_WORKER_CODE 7UL

/* The sleepers' times, far enough apart that no preemption reorders them. */
#define LONG_SLEEP 80UL
#define SHORT_SLEEP 20UL

static void *volatile own_handle;
static volatile unsigned long woken[2];
static volatile unsigned long woken_count;
static volatile unsigned long first_waiting;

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

static unsigned long __stdcall waits_on_itself(void *argument)
{
    (void) argument;

    while (own_handle == 0) {
        yield();
    }

    first_waiting = 1;
    WaitForSingleObject(own_handle, INFINITE);

    return 0;
}

static unsigned long __stdcall returns_soon(void *argument)
{
    unsigned long turn;

    (void) argument;

    for (turn = 0; turn < SECOND_WORKER_TURNS; turn++) {
        yield();
    }

    return SECOND_WORKER_CODE;
}

static unsigned long __stdcall sleeps(void *argument)
{
    unsigned long milliseconds = (unsigned long) argument;

    Sleep(milliseconds);
    woken[woken_count++] = milliseconds;

    return 0;
}

static unsigned long check_sleep(void)
{
    unsigned long bits = 0;
    unsigned long before = ticks();
    unsigned long count_before = GetTickCount();
    unsigned long waited;
    unsigned long counted;
    void *long_sleeper;
    void *short_sleeper;

    Sleep(APP_TIMEOUT_MILLISECONDS);
    waited = ticks() - before;
    counted = GetTickCount() - count_before;

    if (waited >= APP_TIMEOUT_TICKS) {
        bits |= APP_TIMEOUT_SLEPT;
    }
    if (count_before / 10 >= before && counted >= APP_TIMEOUT_TICKS * 10 && counted % 10 == 0 &&
        counted <= (ticks() - before) * 10) {
        bits |= APP_TIMEOUT_TICK_COUNT;
    }

    before = ticks();
    Sleep(0);
    if (ticks() - before < APP_TIMEOUT_TICKS) {
        bits |= APP_TIMEOUT_SLEEP_ZERO;
    }

    long_sleeper = CreateThread(0, 0, sleeps, (void *) LONG_SLEEP, 0, 0);
    short_sleeper = CreateThread(0, 0, sleeps, (void *) SHORT_SLEEP, 0, 0);
    if (long_sleeper != 0 && short_sleeper != 0 &&
        WaitForSingleObject(long_sleeper, LONG_TIMEOUT) == WAIT_OBJECT_0 &&
        WaitForSingleObject(short_sleeper, LONG_TIMEOUT) == WAIT_OBJECT_0 && woken_count == 2 &&
        woken[0] == SHORT_SLEEP && woken[1] == LONG_SLEEP) {
        bits |= APP_TIMEOUT_SLEEP_ORDER;
    }

    return bits;
}

void mainCRTStartup(void)
{
    unsigned long bits = 0;
    unsigned long code = 0;
    unsigned long before;
    unsigned long waited;
    void *first = CreateThread(0, 0, waits_on_itself, 0, 0, 0);
    void *second;

    if (first == 0) {
        ExitProcess(0);
    }

    own_handle = first;

    while (!first_waiting) {
        yield();
    }

    if (WaitForSingleObject(first, 0) == WAIT_TIMEOUT) {
        bits |= APP_TIMEOUT_POLLED;
    }

    before = ticks();
    if (WaitForSingleObject(first, APP_TIMEOUT_MILLISECONDS) == WAIT_TIMEOUT) {
        bits |= APP_TIMEOUT_EXPIRED;
    }
    waited = ticks() - before;

    if (waited >= APP_TIMEOUT_TICKS) {
        bits |= APP_TIMEOUT_WAITED;
    }

    if (GetExitCodeThread(first, &code) && code == STILL_ACTIVE) {
        bits |= APP_TIMEOUT_STILL_ACTIVE;
    }

    second = CreateThread(0, 0, returns_soon, 0, 0, 0);
    before = ticks();
    if (second != 0 && WaitForSingleObject(second, LONG_TIMEOUT) == WAIT_OBJECT_0 &&
        ticks() - before < LONG_TIMEOUT_TICKS && GetExitCodeThread(second, &code) &&
        code == SECOND_WORKER_CODE) {
        bits |= APP_TIMEOUT_SIGNALLED;
    }

    bits |= check_sleep();

    ExitProcess(APP_CHECKS_STATUS(bits));
}
