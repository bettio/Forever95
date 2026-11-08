/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The TG18 thread program. The primary thread makes its own workers through
 * CreateThread and checks what Win32 promises about them: the TID each is
 * given, STILL_ACTIVE and then the exit code, a wait that returns at once or
 * blocks until the end, ExitThread from a nested call, the refusals, and a
 * stack and thread block of each thread's own. Then it makes and ends
 * APP_THREADS_CYCLES more, more than a process can hold at once, so the run
 * can only finish if an ended, unnamed thread is given back.
 *
 * Built with SPIN, every wait for another thread is a busy loop instead of a
 * yield, so only preemption moves it on. Built with EXIT_LAST, the primary
 * thread calls ExitThread with its worker still running, and the process
 * ends when the worker returns, with what the worker returned.
 */

#include "app_checks.h"

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                   unsigned long dwStackSize,
                                                   unsigned long(__stdcall *lpStartAddress)(void *),
                                                   void *lpParameter, unsigned long dwCreationFlags,
                                                   unsigned long *lpThreadId);
__declspec(dllimport) void __stdcall ExitThread(unsigned long dwExitCode);
__declspec(dllimport) unsigned long __stdcall GetCurrentThreadId(void);
__declspec(dllimport) int __stdcall GetExitCodeThread(void *hThread, unsigned long *lpExitCode);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void *__stdcall GetStdHandle(unsigned long nStdHandle);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) int __stdcall WriteFile(void *hFile, const void *lpBuffer,
                                              unsigned long nNumberOfBytesToWrite,
                                              unsigned long *lpNumberOfBytesWritten,
                                              void *lpOverlapped);

#define STD_OUTPUT_HANDLE ((unsigned long) -11)
/* No flag CreateThread knows: CREATE_SUSPENDED is the one it does (process.spawn holds it). */
#define UNKNOWN_CREATION_FLAG 0x00000008UL
#define STILL_ACTIVE 0x00000103UL
#define WAIT_OBJECT_0 0x00000000UL
#define WAIT_TIMEOUT 0x00000102UL
#define WAIT_FAILED 0xFFFFFFFFUL
#define INFINITE 0xFFFFFFFFUL
#define ERROR_INVALID_HANDLE 6UL
#define ERROR_INVALID_PARAMETER 87UL

#define YIELD 0xF005UL

/* What the first worker returns, and what it is given. */
#define WORKER_CODE 0x00C0FFEEUL
#define WORKER_ARGUMENT 0x5EEDUL

/* How long the EXIT_LAST worker carries on after the primary thread is gone. */
#define EXIT_LAST_TURNS 16UL

static volatile unsigned long worker_tid;
static volatile unsigned long worker_argument;
static volatile unsigned long release_worker;
static volatile unsigned long after_exit_thread;
static volatile unsigned long cycles_ended;

/* Each thread's view of its own stack and thread block. */
typedef struct
{
    unsigned long esp;
    unsigned long high;
    unsigned long low;
} StackView;

static volatile StackView worker_view;

static void pass_turn(void)
{
#ifdef SPIN
    /* A few instructions of nothing; the timer is what moves the thread on. */
    __asm__ __volatile__("nop" : : : "memory");
#else
    unsigned long id = YIELD;

    __asm__ __volatile__("int $0x30" : "+a"(id) : : "ecx", "edx", "memory", "cc");
#endif
}

static void view_stack(volatile StackView *view)
{
    unsigned long esp;
    unsigned long high;
    unsigned long low;

    __asm__ __volatile__("movl %%esp, %0\n\t"
                         "movl %%fs:4, %1\n\t"
                         "movl %%fs:8, %2"
                         : "=r"(esp), "=r"(high), "=r"(low));
    view->esp = esp;
    view->high = high;
    view->low = low;
}

static int stack_is_own(const volatile StackView *view)
{
    return view->low < view->high && view->esp >= view->low && view->esp < view->high;
}

static unsigned long __stdcall held_worker(void *argument)
{
    worker_argument = (unsigned long) argument;
    view_stack(&worker_view);
    worker_tid = GetCurrentThreadId();

    while (!release_worker) {
        pass_turn();
    }

    return WORKER_CODE;
}

static void end_from_inside(void)
{
    ExitThread(APP_THREADS_EXIT_THREAD_CODE);
    after_exit_thread = 1;
}

static unsigned long __stdcall exiting_worker(void *argument)
{
    (void) argument;
    end_from_inside();
    after_exit_thread = 1;

    return 0;
}

static unsigned long __stdcall cycle_worker(void *argument)
{
    (void) argument;
    cycles_ended++;

    return 0;
}

static unsigned long check_first_worker(void)
{
    unsigned long bits = 0;
    unsigned long tid = 0;
    unsigned long code = 0;
    StackView own;
    void *thread;

    thread = CreateThread(0, 0, held_worker, (void *) WORKER_ARGUMENT, 0, &tid);
    if (thread == 0) {
        return 0;
    }

    while (worker_tid == 0) {
        pass_turn();
    }

    view_stack(&own);

    if (tid != 0 && tid == worker_tid && tid != GetCurrentThreadId()) {
        bits |= APP_THREADS_CREATED;
    }

    if (worker_argument == WORKER_ARGUMENT) {
        bits |= APP_THREADS_ARGUMENT;
    }

    if (stack_is_own(&own) && stack_is_own(&worker_view) && own.high != worker_view.high &&
        (own.high <= worker_view.low || worker_view.high <= own.low)) {
        bits |= APP_THREADS_STACKS;
    }

    if (GetExitCodeThread(thread, &code) && code == STILL_ACTIVE &&
        WaitForSingleObject(thread, 0) == WAIT_TIMEOUT) {
        bits |= APP_THREADS_STILL_ACTIVE;
    }

    release_worker = 1;

    if (WaitForSingleObject(thread, INFINITE) == WAIT_OBJECT_0 && GetExitCodeThread(thread, &code) &&
        code == WORKER_CODE && WaitForSingleObject(thread, 0) == WAIT_OBJECT_0) {
        bits |= APP_THREADS_EXIT_CODE;
    }

    if (CloseHandle(thread) && !CloseHandle(thread) && GetLastError() == ERROR_INVALID_HANDLE) {
        bits |= APP_THREADS_BAD_HANDLE;
    }

    return bits;
}

static unsigned long check_exit_thread(void)
{
    unsigned long code = 0;
    void *thread = CreateThread(0, 0, exiting_worker, 0, 0, 0);

    if (thread == 0 || WaitForSingleObject(thread, INFINITE) != WAIT_OBJECT_0 ||
        !GetExitCodeThread(thread, &code) || !CloseHandle(thread)) {
        return 0;
    }

    return code == APP_THREADS_EXIT_THREAD_CODE && !after_exit_thread ? APP_THREADS_EXIT_THREAD : 0;
}

/* Handles that name no thread, and a thread handle where a file is wanted. */
static unsigned long check_refusals(unsigned long bits)
{
    void *output = GetStdHandle(STD_OUTPUT_HANDLE);
    unsigned long code = 0;
    unsigned long written = 0;
    unsigned long tid = 0;
    int refused = 1;

    if (WaitForSingleObject(output, 0) != WAIT_FAILED || GetLastError() != ERROR_INVALID_HANDLE) {
        refused = 0;
    }

    if (GetExitCodeThread(output, &code) || GetLastError() != ERROR_INVALID_HANDLE) {
        refused = 0;
    }

    void *thread = CreateThread(0, 0, cycle_worker, 0, 0, 0);

    if (thread == 0 || WriteFile(thread, "x", 1, &written, 0) ||
        GetLastError() != ERROR_INVALID_HANDLE) {
        refused = 0;
    }

    if (thread != 0) {
        WaitForSingleObject(thread, INFINITE);
        CloseHandle(thread);
    }

    if (!refused) {
        bits &= ~APP_THREADS_BAD_HANDLE;
    }

    if (CreateThread(0, 0, cycle_worker, 0, UNKNOWN_CREATION_FLAG, &tid) == 0 &&
        GetLastError() == ERROR_INVALID_PARAMETER && tid == 0) {
        bits |= APP_THREADS_FLAGS;
    }

    return bits;
}

/*
 * Half the cycles close the handle before the thread has ended, and leave it
 * to end unnamed; the other half wait for it first. Either way nothing is
 * left holding the slot once the thread is gone.
 */
static unsigned long run_cycles(void)
{
    unsigned long cycle;
    unsigned long last_tid = 0;

    for (cycle = 0; cycle < APP_THREADS_CYCLES; cycle++) {
        unsigned long tid = 0;
        unsigned long ended = cycles_ended;
        void *thread = CreateThread(0, 0x1000, cycle_worker, 0, 0, &tid);

        if (thread == 0 || tid <= last_tid) {
            return 0;
        }

        last_tid = tid;

        if (cycle % 2 == 0) {
            if (!CloseHandle(thread)) {
                return 0;
            }

            while (cycles_ended == ended) {
                pass_turn();
            }
        } else if (WaitForSingleObject(thread, INFINITE) != WAIT_OBJECT_0 || !CloseHandle(thread)) {
            return 0;
        }
    }

    return APP_THREADS_CYCLES_DONE;
}

#ifdef EXIT_LAST
static unsigned long __stdcall last_worker(void *argument)
{
    unsigned long turn;

    (void) argument;

    for (turn = 0; turn < EXIT_LAST_TURNS; turn++) {
        pass_turn();
    }

    return APP_CHECKS_STATUS(APP_THREADS_CREATED);
}

void mainCRTStartup(void)
{
    void *thread = CreateThread(0, 0, last_worker, 0, 0, 0);

    if (thread == 0 || !CloseHandle(thread)) {
        ExitProcess(0);
    }

    ExitThread(APP_THREADS_PRIMARY_EXIT);
    ExitProcess(0);
}
#else
void mainCRTStartup(void)
{
    unsigned long bits = check_first_worker();

    bits |= check_exit_thread();
    bits = check_refusals(bits);
    bits |= run_cycles();

    ExitProcess(APP_CHECKS_STATUS(bits));
}
#endif
