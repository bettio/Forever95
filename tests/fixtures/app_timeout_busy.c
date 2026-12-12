/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A timed wait ends while another thread is in a long kernel call (ADR-351).
 * The worker sleeps one tick; the primary thread then commits memory, which
 * takes several ticks inside the kernel. The wait's deadline comes in the
 * middle of the call, and the worker has to have run by the time the call
 * returns: it reads the flag the primary thread sets right after it.
 *
 * Then the worker sleeps again while two threads spin in their own code and
 * nothing else enters the kernel: the deadline is served on a spinner's way
 * back from its tick, and the worker is late by no more than a tick and one
 * quantum for each spinner queued ahead of it.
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
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) void *__stdcall VirtualAlloc(void *lpAddress, unsigned long dwSize,
                                                   unsigned long flAllocationType,
                                                   unsigned long flProtect);
__declspec(dllimport) int __stdcall VirtualFree(void *lpAddress, unsigned long dwSize,
                                                unsigned long dwFreeType);

#define MEM_COMMIT 0x1000UL
#define MEM_RESERVE 0x2000UL
#define MEM_RELEASE 0x8000UL
#define PAGE_READWRITE 0x04UL
#define INFINITE 0xFFFFFFFFUL

#define YIELD 0xF005UL
#define TICKS 0xF007UL

/*
 * Two ticks: long enough that the deadline cannot come before the long call
 * starts, short enough that it comes well inside it.
 */
#define WORKER_SLEEP 20UL
#define WORKER_SLEEP_TICKS 2UL

/* The commit is doubled from the first size until it takes long enough. */
#define FIRST_SIZE 0x00100000UL
#define LAST_SIZE 0x08000000UL

/* The second sleep, among the spinners: three ticks. */
#define SPIN_SLEEP 30UL
#define SPIN_SLEEP_TICKS 3UL
#define SPINNERS 2UL

static volatile unsigned long stop_spinning;
static volatile unsigned long spun_sleep;

static volatile unsigned long sleeping;
static volatile unsigned long after_call;
static volatile unsigned long saw_after_call = 1;
static volatile unsigned long slept_at;
static volatile unsigned long woke_at;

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

static unsigned long __stdcall sleeper(void *argument)
{
    (void) argument;

    slept_at = ticks();
    sleeping = 1;
    Sleep(WORKER_SLEEP);
    woke_at = ticks();
    saw_after_call = after_call;

    return 0;
}

static unsigned long __stdcall spinner(void *argument)
{
    (void) argument;

    while (!stop_spinning) {
    }

    return 0;
}

static unsigned long __stdcall spin_sleeper(void *argument)
{
    unsigned long before = ticks();

    (void) argument;

    Sleep(SPIN_SLEEP);
    spun_sleep = ticks() - before;
    stop_spinning = 1;

    return 0;
}

/* How many ticks one commit of size bytes takes; the memory is given back. */
static unsigned long commit_ticks(unsigned long size)
{
    unsigned long before = ticks();
    void *memory = VirtualAlloc(0, size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    unsigned long spent = ticks() - before;

    if (memory == 0) {
        return 0;
    }
    VirtualFree(memory, 0, MEM_RELEASE);

    return spent;
}

void mainCRTStartup(void)
{
    unsigned long bits = 0;
    unsigned long size = FIRST_SIZE;
    unsigned long before;
    unsigned long ended;
    void *worker;
    void *memory;

    while (size < LAST_SIZE && commit_ticks(size) < APP_TIMEOUT_BUSY_CALL_TICKS) {
        size *= 2;
    }

    worker = CreateThread(0, 0, sleeper, 0, 0, 0);
    if (worker == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }

    /* Twice more after it said so, so that it is asleep, not on its way there. */
    while (!sleeping) {
        yield();
    }
    yield();
    yield();

    before = ticks();
    memory = VirtualAlloc(0, size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    after_call = 1;
    ended = ticks();

    WaitForSingleObject(worker, INFINITE);
    if (memory != 0) {
        VirtualFree(memory, 0, MEM_RELEASE);
    }

    /*
     * The deadline, at least two ticks after slept_at and at most three, had
     * not come when the call began, and had when it ended.
     */
    if (memory != 0 && before < slept_at + WORKER_SLEEP_TICKS &&
        ended >= slept_at + WORKER_SLEEP_TICKS + 2) {
        bits |= APP_TIMEOUT_BUSY_CALL_LONG;
    }
    if (saw_after_call == 0) {
        bits |= APP_TIMEOUT_BUSY_BEFORE_RETURN;
    }
    if (woke_at - slept_at >= WORKER_SLEEP_TICKS) {
        bits |= APP_TIMEOUT_BUSY_NOT_EARLY;
    }
    if (woke_at != 0 && woke_at <= ended) {
        bits |= APP_TIMEOUT_BUSY_IN_CALL;
    }

    {
        void *spinners[SPINNERS];
        void *sleeper_thread = CreateThread(0, 0, spin_sleeper, 0, 0, 0);
        unsigned long i;

        for (i = 0; i < SPINNERS; i++) {
            spinners[i] = CreateThread(0, 0, spinner, 0, 0, 0);
        }
        if (sleeper_thread != 0) {
            WaitForSingleObject(sleeper_thread, INFINITE);
        }
        stop_spinning = 1;
        for (i = 0; i < SPINNERS; i++) {
            if (spinners[i] != 0) {
                WaitForSingleObject(spinners[i], INFINITE);
            }
        }
        if (sleeper_thread != 0 && spun_sleep >= SPIN_SLEEP_TICKS &&
            spun_sleep <= SPIN_SLEEP_TICKS + 1 + SPINNERS + 1) {
            bits |= APP_TIMEOUT_BUSY_SPINNERS;
        }
    }

    ExitProcess(APP_CHECKS_STATUS(bits));
}
