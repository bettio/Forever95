/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "kernel32.h"

#include "console.h"
#include "handle_table.h"
#include "process.h"
#include "scheduler.h"
#include "shared_objects.h"
#include "syscall.h"
#include "thread.h"
#include "tls.h"
#include "waitable.h"

/*
 * Windows 95 starts a program's own threads with the x87 at 53-bit precision,
 * though the program's first thread and its DLLs' attach start at 64
 * (Q59X87: 0x027F against 0x037F), and a creator's control word does not
 * reach them.
 */
#define CREATED_THREAD_FPU_CONTROL 0x027FU

/*
 * The new thread starts in the startup code, which calls the start routine
 * and hands what it returns to ExitThread's path (spec section 10.5).
 * CREATE_SUSPENDED holds it until a ResumeThread, as a suspended child's
 * thread is held (Q54PROC); any other flag is refused (spec section 12.1,
 * ADR-062).
 *
 * By its documentation Windows 95 refuses a NULL lpThreadId, but it made
 * Q100END's thread without one. So it is accepted here, as by later Windows
 * versions.
 */
DWORD WINAPI k32_CreateThread(void *lpThreadAttributes, DWORD dwStackSize, DWORD lpStartAddress,
                              void *lpParameter, DWORD dwCreationFlags, DWORD *lpThreadId)
{
    if ((dwCreationFlags & ~CREATE_SUSPENDED) != 0 || dwStackSize > THREAD_STACK_SIZE_MAX) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return 0;
    }

    if (lpThreadId != NULL && !process_user_writable(lpThreadId, sizeof(*lpThreadId))) {
        thread_set_last_error(ERROR_NOACCESS);
        return 0;
    }

    Win32Process *process = process_current();
    Thread *thread;

    thread_reclaim_ended(process, process_address_space());

    if (process_create_thread(process, process_stack_size(process, dwStackSize), lpStartAddress,
                              (uint32_t) (uintptr_t) lpParameter, &thread) != ThreadOk) {
        thread_set_last_error(ERROR_NOT_ENOUGH_MEMORY);
        return 0;
    }

    uint32_t handle = handle_table_add(process_handles(), Win32HandleThread, thread);

    if (handle == WIN32_HANDLE_NONE) {
        thread_destroy(process_address_space(), thread);
        thread_set_last_error(ERROR_NOT_ENOUGH_MEMORY);
        return 0;
    }

    thread->reclaimable = true;
    thread->handle_refs = 1;
    handle_table_set_inheritable(process_handles(), handle,
                                 k32_inherit_requested(lpThreadAttributes));
    thread->fpu_control = CREATED_THREAD_FPU_CONTROL;

    /*
     * Checked writable before the thread existed, and nothing has run since, so
     * this copy cannot be refused: the check is what keeps a failure from
     * leaving a thread nobody was told about.
     */
    if (lpThreadId != NULL) {
        uint32_t tid = thread->tid;

        process_copy_out(lpThreadId, &tid, sizeof(tid));
    }

    if ((dwCreationFlags & CREATE_SUSPENDED) != 0) {
        thread->suspend_count = 1;
    } else {
        scheduler_add(thread);
    }

    return handle;
}

/* Returns only when the process ends with it and its DLLs have to hear that. */
void WINAPI k32_ExitThread(DWORD dwExitCode)
{
    process_end_thread(dwExitCode);
}

/*
 * The TID as the kernel numbers it. Windows 95 gives out obfuscated pointers
 * instead, and no program measured here depends on what the value looks like.
 */
DWORD WINAPI k32_GetCurrentThreadId(void)
{
    return thread_current()->tid;
}

/* The PID as the kernel numbers it, for the same reason. */
DWORD WINAPI k32_GetCurrentProcessId(void)
{
    return process_id(thread_current()->process);
}

BOOL WINAPI k32_GetExitCodeThread(DWORD hThread, DWORD *lpExitCode)
{
    const Thread *thread = handle_table_find_thread(process_handles(), hThread);

    if (thread == NULL) {
        thread_set_last_error(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    uint32_t exit_code = thread->state == ThreadTerminated ? thread->exit_code : STILL_ACTIVE;

    if (!process_copy_out(lpExitCode, &exit_code, sizeof(exit_code))) {
        thread_set_last_error(ERROR_NOACCESS);
        return FALSE;
    }

    return TRUE;
}

/* The thread a value names: the caller for the pseudo-handle, or a handle's thread. */
static Thread *named_thread(DWORD handle)
{
    if (handle == K32_PSEUDO_THREAD) {
        return thread_current();
    }

    return handle_table_find_thread(process_handles(), handle);
}

/*
 * Windows 95 takes -2 to 2 and the two ends, -15 and 15; any other value is
 * ERROR_INVALID_PRIORITY and leaves the thread's as it was. The handle is
 * looked at first, so a bad one is ERROR_INVALID_HANDLE whatever the value. A
 * suspended thread takes a value, and so does an ended one while a handle
 * names it (Q93PRIO). Every thread runs at one priority here: the value is
 * kept and read back, not scheduled (ADR-207).
 */
BOOL WINAPI k32_SetThreadPriority(DWORD hThread, int nPriority)
{
    Thread *thread = named_thread(hThread);

    if (thread == NULL) {
        thread_set_last_error(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if ((nPriority < -2 || nPriority > 2) && nPriority != THREAD_PRIORITY_IDLE &&
        nPriority != THREAD_PRIORITY_TIME_CRITICAL) {
        thread_set_last_error(ERROR_INVALID_PRIORITY);
        return FALSE;
    }

    thread->priority = nPriority;

    return TRUE;
}

int WINAPI k32_GetThreadPriority(DWORD hThread)
{
    const Thread *thread = named_thread(hThread);

    if (thread == NULL) {
        thread_set_last_error(ERROR_INVALID_HANDLE);
        return THREAD_PRIORITY_ERROR_RETURN;
    }

    return thread->priority;
}

/* The timer's period, which is what a timeout is counted in (ADR-061). */
#define MILLISECONDS_PER_TICK 10U

/* Rounded up, so a wait never gives up on fewer ticks than asked for. */
static uint32_t ticks_for(DWORD milliseconds)
{
    if (milliseconds == INFINITE) {
        return THREAD_NO_DEADLINE;
    }

    return milliseconds / MILLISECONDS_PER_TICK +
           (milliseconds % MILLISECONDS_PER_TICK != 0 ? 1 : 0);
}

/*
 * A set event lets the wait through at once, and an automatic one is taken
 * by it. Otherwise the thread waits its turn on the event's queue, which a
 * SetEvent ends; a timeout of 0 only looks (Q58REG signalled: 258, the last
 * error left alone).
 */
static DWORD wait_for_event(SharedObject *object, DWORD milliseconds)
{
    SharedEvent *event = &object->as.event;

    if (event->signalled) {
        if (!event->manual_reset) {
            event->signalled = false;
        }

        return WAIT_OBJECT_0;
    }

    if (milliseconds == 0) {
        return WAIT_TIMEOUT;
    }

    return thread_wait_for_object(object, &event->waiters, ticks_for(milliseconds)) ? WAIT_OBJECT_0
                                                                                    : WAIT_TIMEOUT;
}

/* A process is signalled once it has ended (Q54PROC running: 258 at 0 and at 100 ms). */
static DWORD wait_for_process(Win32Process *process, DWORD milliseconds)
{
    if (!process_running(process)) {
        return WAIT_OBJECT_0;
    }

    if (milliseconds == 0) {
        return WAIT_TIMEOUT;
    }

    return thread_wait_for_process(process_ended_queue(process), process_id(process),
                                   ticks_for(milliseconds))
               ? WAIT_OBJECT_0
               : WAIT_TIMEOUT;
}

/*
 * A console's input is signalled while records wait in it (PROVISIONAL: so
 * NT's is; Windows 95's was not measured). A record read by another thread
 * first sends the wait back to its queue for whatever time is left.
 */
static DWORD wait_for_console(Console *console, DWORD milliseconds)
{
    uint32_t ticks = ticks_for(milliseconds);
    uint32_t deadline = scheduler_ticks() + ticks;

    while (console_input_count(&console->input) == 0) {
        uint32_t left = deadline - scheduler_ticks();

        if (milliseconds == 0 || (ticks != THREAD_NO_DEADLINE && (int32_t) left <= 0)) {
            return WAIT_TIMEOUT;
        }
        if (!thread_wait_for_console(console, ticks == THREAD_NO_DEADLINE ? ticks : left)) {
            return WAIT_TIMEOUT;
        }
        if (console->ended) {
            thread_set_last_error(ERROR_INVALID_HANDLE);
            return WAIT_FAILED;
        }
    }

    return WAIT_OBJECT_0;
}

/*
 * A thread, a process and an event are the waitable objects here (spec
 * section 12.4), and a mutex and a semaphore, which go through the waits on
 * many objects (ADR-223). A thread or a process is signalled once it has ended.
 * Waiting for the calling thread or process itself is allowed, as Win32
 * allows it, and only ever times out. A timeout is rounded up to whole ticks,
 * so a wait never gives up on fewer ticks than asked for.
 */
DWORD WINAPI k32_WaitForSingleObject(DWORD hHandle, DWORD dwMilliseconds)
{
    SharedObject *event = handle_table_find_object(process_handles(), hHandle, Win32HandleEvent);

    if (event != NULL) {
        return wait_for_event(event, dwMilliseconds);
    }
    if (handle_table_find_object(process_handles(), hHandle, Win32HandleMutex) != NULL ||
        handle_table_find_object(process_handles(), hHandle, Win32HandleSemaphore) != NULL ||
        handle_table_find_object(process_handles(), hHandle, Win32HandleChange) != NULL) {
        return waitable_wait_one(hHandle, dwMilliseconds);
    }

    Win32Process *process = hHandle == K32_PSEUDO_PROCESS
                                ? process_current()
                                : handle_table_find_process(process_handles(), hHandle);

    if (process != NULL) {
        return wait_for_process(process, dwMilliseconds);
    }

    Console *console = k32_console_input(hHandle);

    if (console != NULL) {
        return wait_for_console(console, dwMilliseconds);
    }

    Thread *target = handle_table_find_thread(process_handles(), hHandle);

    if (target == NULL) {
        thread_set_last_error(ERROR_INVALID_HANDLE);
        return WAIT_FAILED;
    }

    if (target->state == ThreadTerminated) {
        return WAIT_OBJECT_0;
    }

    if (dwMilliseconds == 0) {
        return WAIT_TIMEOUT;
    }

    return thread_wait_for_end(target, ticks_for(dwMilliseconds)) ? WAIT_OBJECT_0 : WAIT_TIMEOUT;
}

/*
 * Sleep(0) gives the rest of the quantum to whichever thread is next, and
 * returns at once when there is none. Any other time is rounded up to whole
 * ticks, so a thread never wakes early; INFINITE never wakes it at all.
 */
void WINAPI k32_Sleep(DWORD dwMilliseconds)
{
    if (dwMilliseconds == 0) {
        scheduler_yield(syscall_frame());
        return;
    }

    thread_sleep(ticks_for(dwMilliseconds));
}

/*
 * An alertable sleep makes the calls queued to its thread, before it sleeps
 * or as soon as one comes, and one that runs out answers WAIT_TIMEOUT, not 0
 * (Q100SYNC sleep_on, sleep_ex, two_late, apo).
 */
DWORD WINAPI k32_SleepEx(DWORD dwMilliseconds, BOOL bAlertable)
{
    if (bAlertable == FALSE) {
        k32_Sleep(dwMilliseconds);
        return 0;
    }

    if (k32_queued_calls_run()) {
        return WAIT_IO_COMPLETION;
    }
    thread_set_alertable(true);
    k32_Sleep(dwMilliseconds);
    thread_set_alertable(false);

    return k32_queued_calls_run() ? WAIT_IO_COMPLETION : WAIT_TIMEOUT;
}

/*
 * Windows 95's answer is a number of its own that is not 0, with the last
 * error kept (Q100SYNC apo). PROVISIONAL: a handle that names no thread, a
 * thread that has ended, and one that has not begun yet, whose calls wait
 * here for its first alertable wait.
 */
DWORD WINAPI k32_QueueUserAPC(DWORD pfnAPC, DWORD hThread, DWORD dwData)
{
    Thread *thread = hThread == K32_PSEUDO_THREAD
                         ? thread_current()
                         : handle_table_find_thread(process_handles(), hThread);

    if (thread == NULL || thread->state == ThreadTerminated) {
        thread_set_last_error(ERROR_INVALID_HANDLE);
        return 0;
    }
    if (!thread_call_queue(thread, pfnAPC, dwData)) {
        thread_set_last_error(ERROR_NOT_ENOUGH_MEMORY);
        return 0;
    }

    return 1;
}

/*
 * Milliseconds since boot, counted by the timer: it moves in steps of one
 * tick, 10 ms, where Windows 95's moves in finer ones (Q05TIMER measured a
 * 248 ms interval). Nothing measured depends on the finer step.
 */
DWORD WINAPI k32_GetTickCount(void)
{
    return scheduler_ticks() * MILLISECONDS_PER_TICK;
}

/* Windows 95's counter runs at the PIT's input clock, and says so in this number. */
#define PERFORMANCE_FREQUENCY 1193180U

/*
 * A buffer that cannot be written answers FALSE, with ERROR_NOACCESS
 * (PROVISIONAL). For NULL, Windows 95 answers 1 and leaves the last error
 * alone (Q107KRN).
 */
static BOOL give_count(uint32_t *out, uint64_t count)
{
    uint32_t halves[2] = {(uint32_t) count, (uint32_t) (count >> 32)};

    if (!process_copy_out(out, halves, sizeof(halves))) {
        thread_set_last_error(ERROR_NOACCESS);
        return FALSE;
    }

    return TRUE;
}

BOOL WINAPI k32_QueryPerformanceFrequency(uint32_t *lpFrequency)
{
    return give_count(lpFrequency, PERFORMANCE_FREQUENCY);
}

BOOL WINAPI k32_QueryPerformanceCounter(uint32_t *lpPerformanceCount)
{
    return give_count(lpPerformanceCount, scheduler_counts());
}

_Static_assert(THREAD_TLS_SLOTS == TLS_MINIMUM_AVAILABLE, "a thread holds a value for every slot");

/*
 * A slot is zeroed in every thread when it is taken back, so a program never
 * reads what an earlier owner of the slot left there (spec section 12.2). What
 * a thread has put into one that nobody had stays there: Windows 95 gives it
 * out as it is (Q135 alloc_behind_a_set).
 */
DWORD WINAPI k32_TlsAlloc(void)
{
    uint32_t slot;

    if (!tls_alloc(process_tls(), &slot)) {
        thread_set_last_error(ERROR_NO_MORE_ITEMS);
        return TLS_OUT_OF_INDEXES;
    }

    return slot;
}

BOOL WINAPI k32_TlsFree(DWORD dwTlsIndex)
{
    if (!tls_free(process_tls(), dwTlsIndex)) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    thread_clear_tls_slot(process_current(), dwTlsIndex);

    return TRUE;
}

/*
 * KERNEL32's own code does these two without the kernel (user_startup.S), so
 * only a program that makes the call by its number comes here.
 */
DWORD WINAPI k32_TlsGetValue(DWORD dwTlsIndex)
{
    DWORD value = 0;
    bool found = dwTlsIndex < THREAD_TLS_SLOTS &&
                 process_copy_in(&value, thread_tls_value(dwTlsIndex), sizeof(value));

    thread_set_last_error(found ? ERROR_SUCCESS : ERROR_INVALID_PARAMETER);

    return value;
}

BOOL WINAPI k32_TlsSetValue(DWORD dwTlsIndex, DWORD lpTlsValue)
{
    if (dwTlsIndex >= THREAD_TLS_SLOTS ||
        !process_copy_out(thread_tls_value(dwTlsIndex), &lpTlsValue, sizeof(lpTlsValue))) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    return TRUE;
}
