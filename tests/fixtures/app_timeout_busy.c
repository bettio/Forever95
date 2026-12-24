/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A timed wait ends while another thread is in a long kernel call (ADR-351).
 * The worker sleeps two ticks; the primary thread then commits memory, which
 * takes many ticks inside the kernel. The wait's deadline comes in the middle
 * of the call, and the worker has to have run by the time the call returns.
 * What the worker saw says which: it reads the flag the primary thread sets
 * right before the call, and the one it sets right after.
 *
 * The ticks the program reads cannot say where the deadline fell: after the
 * host stops QEMU for a while, several ticks come at once, in the program's
 * own code as well as in the call. So the worker's flags decide, read first
 * thing once it is back in its own code. Even so, a tick that came while the
 * kernel switched to the worker can end the worker's quantum before that
 * first instruction, and the primary thread runs on: so five trials are made,
 * and most of those in which the worker woke after the call began have to
 * show it. A kernel that ended the wait only after the call returned would
 * pass a trial only through the same chance.
 *
 * Then the worker sleeps again while two threads spin in their own code and
 * nothing else enters the kernel: the deadline is served on a spinner's way
 * back from its tick. Were it served nowhere else than in the kernel's own
 * calls, the worker would never wake, nor the spinners stop.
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
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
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

/* Two ticks: the call starts well before the deadline, which comes well inside it. */
#define WORKER_SLEEP 20UL
#define WORKER_SLEEP_TICKS 2UL

/* The trials made, and how many in which the worker woke after the call began have to count. */
#define TRIALS 5UL
#define TRIALS_COUNTED 3UL

/* Calibration's measurements, the least of which is taken: a stall only lengthens one. */
#define MEASUREMENTS 3UL

/* The commit is doubled from the first size until it takes long enough. */
#define FIRST_SIZE 0x00100000UL
#define LAST_SIZE 0x10000000UL

/* The second sleep, among the spinners: three ticks. */
#define SPIN_SLEEP 30UL
#define SPIN_SLEEP_TICKS 3UL
#define SPINNERS 2UL

static volatile unsigned long stop_spinning;
static volatile unsigned long spun_sleep;

static volatile unsigned long sleeping;
static volatile unsigned long in_call;
static volatile unsigned long after_call;
static volatile unsigned long saw_in_call;
static volatile unsigned long saw_after_call;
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
    saw_in_call = in_call;
    saw_after_call = after_call;
    woke_at = ticks();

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

/* How many ticks one commit of size bytes takes at least; the memory is given back. */
static unsigned long commit_ticks(unsigned long size)
{
    unsigned long least = 0xFFFFFFFFUL;
    unsigned long i;

    for (i = 0; i < MEASUREMENTS; i++) {
        unsigned long before = ticks();
        void *memory = VirtualAlloc(0, size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        unsigned long spent = ticks() - before;

        if (memory == 0) {
            return 0;
        }
        VirtualFree(memory, 0, MEM_RELEASE);
        if (spent < least) {
            least = spent;
        }
    }

    return least;
}

/*
 * One trial: the worker asleep, then the long call made. Whether the call took
 * long enough to measure; the worker's flags are in saw_in_call and
 * saw_after_call.
 */
static int trial(unsigned long size)
{
    unsigned long before;
    unsigned long spent;
    void *memory;
    void *worker;

    sleeping = 0;
    in_call = 0;
    after_call = 0;
    saw_in_call = 0;
    saw_after_call = 1;
    worker = CreateThread(0, 0, sleeper, 0, 0, 0);
    if (worker == 0) {
        return 0;
    }

    /* Twice more after it said so, so that it is asleep, not on its way there. */
    while (!sleeping) {
        yield();
    }
    yield();
    yield();

    before = ticks();
    in_call = 1;
    memory = VirtualAlloc(0, size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    after_call = 1;
    spent = ticks() - before;

    WaitForSingleObject(worker, INFINITE);
    CloseHandle(worker);
    if (memory == 0) {
        return 0;
    }
    VirtualFree(memory, 0, MEM_RELEASE);

    return spent >= APP_TIMEOUT_BUSY_CALL_TICKS / 3;
}

void mainCRTStartup(void)
{
    unsigned long bits = 0;
    unsigned long size = FIRST_SIZE;
    unsigned long counted = 0;
    unsigned long before_return = 0;
    unsigned long i;
    int long_enough = 1;
    int not_early = 1;

    while (size < LAST_SIZE && commit_ticks(size) < APP_TIMEOUT_BUSY_CALL_TICKS) {
        size *= 2;
    }

    for (i = 0; i < TRIALS; i++) {
        long_enough = trial(size) && long_enough;
        if (!saw_in_call) {
            continue;
        }
        counted++;
        if (saw_after_call == 0) {
            before_return++;
        }
        if (woke_at - slept_at < WORKER_SLEEP_TICKS) {
            not_early = 0;
        }
    }

    if (long_enough) {
        bits |= APP_TIMEOUT_BUSY_CALL_LONG;
    }
    if (counted >= TRIALS_COUNTED && before_return * 2 > counted) {
        bits |= APP_TIMEOUT_BUSY_BEFORE_RETURN;
    }
    if (counted >= TRIALS_COUNTED && not_early) {
        bits |= APP_TIMEOUT_BUSY_NOT_EARLY;
    }
    if (counted >= TRIALS_COUNTED) {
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
        if (sleeper_thread != 0 && spun_sleep >= SPIN_SLEEP_TICKS) {
            bits |= APP_TIMEOUT_BUSY_SPINNERS;
        }
    }

    ExitProcess(APP_CHECKS_STATUS(bits));
}
