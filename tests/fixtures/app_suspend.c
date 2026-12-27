/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The suspend program: SuspendThread and ResumeThread answer as run 5
 * measured Windows 95 (Q63PROC susp_own, susp_child and ended_thread), and a
 * suspended thread runs none of its code: one counting in a loop stops until
 * its last resume, one blocked in a wait goes on only after it, one that
 * never ran starts only after it, and one that suspends itself waits for
 * another's resume. A thread left suspended ends with the process. And a
 * thread suspended as it is about to run its first quantum, whenever the tick
 * comes, is not lost by it. It reports what it found in its exit status
 * (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                   unsigned long dwStackSize,
                                                   unsigned long(__stdcall *lpStartAddress)(void *),
                                                   void *lpParameter,
                                                   unsigned long dwCreationFlags,
                                                   unsigned long *lpThreadId);
__declspec(dllimport) unsigned long __stdcall SuspendThread(void *hThread);
__declspec(dllimport) unsigned long __stdcall ResumeThread(void *hThread);
__declspec(dllimport) void *__stdcall GetCurrentThread(void);
__declspec(dllimport) void *__stdcall CreateEventA(void *lpEventAttributes, int bManualReset,
                                                   int bInitialState, const char *lpName);
__declspec(dllimport) int __stdcall SetEvent(void *hEvent);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define WAIT_OBJECT_0 0x00000000UL
#define INFINITE 0xFFFFFFFFUL
#define NONE 0xFFFFFFFFUL
#define ERROR_INVALID_HANDLE 6UL
#define ERROR_NO_MORE_ITEMS 259UL
#define KEPT 0x20005A5AUL

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static volatile unsigned long counted[2];
static volatile unsigned long after_wait;
static volatile unsigned long after_own;
static volatile unsigned long stop;
static volatile unsigned long spins;
static void *event;

static unsigned long __stdcall counter(void *argument)
{
    volatile unsigned long *count = (volatile unsigned long *) argument;

    for (;;) {
        (*count)++;
    }
}

static unsigned long __stdcall waiter(void *argument)
{
    (void) argument;
    if (WaitForSingleObject(event, INFINITE) == WAIT_OBJECT_0) {
        after_wait = 1;
    }

    return 0;
}

static unsigned long __stdcall own(void *argument)
{
    (void) argument;
    after_own = SuspendThread(GetCurrentThread()) + 1;

    return 0;
}

/* It computes until it is told to end, and calls nothing meanwhile. */
static unsigned long __stdcall spinner(void *argument)
{
    (void) argument;
    while (stop == 0) {
        spins++;
    }

    return 0;
}

static unsigned long __stdcall quick(void *argument)
{
    (void) argument;

    return 0;
}

/* Whether a thread's count moves over a while. */
static int moving(volatile unsigned long *count)
{
    unsigned long before = *count;

    Sleep(60);

    return *count != before;
}

/* Q63PROC's sequence: two suspends, three resumes, the counter stopped between. */
static int counts_right(int *stopped)
{
    unsigned long answer[5];
    void *thread = CreateThread(0, 0, counter, (void *) &counted[0], 0, 0);
    int right = thread != 0 && moving(&counted[0]);

    CALL(answer[0] = SuspendThread(thread));
    CALL(answer[1] = SuspendThread(thread));
    Sleep(30);
    *stopped = !moving(&counted[0]);
    CALL(answer[2] = ResumeThread(thread));
    *stopped = *stopped && !moving(&counted[0]);
    CALL(answer[3] = ResumeThread(thread));
    *stopped = *stopped && moving(&counted[0]);
    SetLastError(KEPT);
    CALL(answer[4] = ResumeThread(thread));
    right = right && answer[0] == 0 && answer[1] == 1 && answer[2] == 2 && answer[3] == 1 &&
            answer[4] == NONE && GetLastError() == KEPT;

    /* Left suspended, it ends with the process. */
    SuspendThread(thread);
    CloseHandle(thread);

    return right;
}

/* Suspended while it waits, it goes on only after its resume. */
static int waiting_right(void)
{
    void *thread;
    int right;

    event = CreateEventA(0, 0, 0, 0);
    thread = CreateThread(0, 0, waiter, 0, 0, 0);
    Sleep(50);
    right = SuspendThread(thread) == 0;
    SetEvent(event);
    Sleep(60);
    right = right && after_wait == 0 && ResumeThread(thread) == 1 &&
            WaitForSingleObject(thread, 1000) == WAIT_OBJECT_0 && after_wait == 1;
    CloseHandle(thread);

    return right && CloseHandle(event);
}

/*
 * Suspended at once, before it has most likely run at all, it does not run
 * until its resume (a tick between the two calls may let it count a little
 * first).
 */
static int unstarted_right(void)
{
    void *thread = CreateThread(0, 0, counter, (void *) &counted[1], 0, 0);
    int right = SuspendThread(thread) == 0;

    right = right && !moving(&counted[1]) && ResumeThread(thread) == 1 && moving(&counted[1]);
    SuspendThread(thread);
    CloseHandle(thread);

    return right;
}

/*
 * The same over and over, under the suite's fast ticks, so that one comes
 * while a new thread is being suspended, which then runs a quantum first: each
 * goes on after its resume.
 */
#define OFTEN 4000

static int often_right(void)
{
    int right = 1;
    int i;

    for (i = 0; right && i < OFTEN; i++) {
        void *thread;

        stop = 0;
        thread = CreateThread(0, 0, spinner, 0, 0, 0);
        right = SuspendThread(thread) == 0;
        stop = 1;
        right = ResumeThread(thread) == 1 && right &&
                WaitForSingleObject(thread, 1000) == WAIT_OBJECT_0;
        CloseHandle(thread);
    }

    return right;
}

/* A thread that suspends itself waits there until another resumes it. */
static int own_right(void)
{
    void *thread = CreateThread(0, 0, own, 0, 0, 0);
    int right;

    Sleep(60);
    right = after_own == 0 && ResumeThread(thread) == 1 &&
            WaitForSingleObject(thread, 1000) == WAIT_OBJECT_0 && after_own == 1;
    CloseHandle(thread);

    return right;
}

/* Q63PROC ended_thread: both answer -1 with ERROR_NO_MORE_ITEMS; a handle that is no thread's, 6. */
static int ended_right(void)
{
    void *thread = CreateThread(0, 0, quick, 0, 0, 0);
    unsigned long answer[3];
    unsigned long error[3];

    WaitForSingleObject(thread, 1000);
    SetLastError(KEPT);
    CALL(answer[0] = SuspendThread(thread));
    error[0] = GetLastError();
    SetLastError(KEPT);
    CALL(answer[1] = ResumeThread(thread));
    error[1] = GetLastError();
    SetLastError(KEPT);
    CALL(answer[2] = SuspendThread((void *) 0x1234));
    error[2] = GetLastError();
    CloseHandle(thread);

    return answer[0] == NONE && error[0] == ERROR_NO_MORE_ITEMS && answer[1] == NONE &&
           error[1] == ERROR_NO_MORE_ITEMS && answer[2] == NONE && error[2] == ERROR_INVALID_HANDLE;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    int stopped = 0;

    if (counts_right(&stopped)) {
        checks |= APP_SUSPEND_COUNTS;
    }
    if (stopped) {
        checks |= APP_SUSPEND_STOPPED;
    }
    if (waiting_right()) {
        checks |= APP_SUSPEND_WAITING;
    }
    if (unstarted_right()) {
        checks |= APP_SUSPEND_UNSTARTED;
    }
    if (often_right()) {
        checks |= APP_SUSPEND_OFTEN;
    }
    if (own_right()) {
        checks |= APP_SUSPEND_OWN;
    }
    if (ended_right()) {
        checks |= APP_SUSPEND_ENDED;
    }
    if (stack_balanced) {
        checks |= APP_SUSPEND_STACK_BALANCE;
    }

    SetLastError(0);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
