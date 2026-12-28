/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* STYLE EXCEPTION: entry points keep the Windows spelling of the API they
 * implement, so the export table and the implementation read alike.
 */

#include "kernel32.h"

#include "console.h"
#include "handle_table.h"
#include "process.h"
#include "scheduler.h"
#include "shared_objects.h"
#include "thread.h"
#include "waitable.h"

#define WAIT_MANY_MAX WAITABLE_MAX

/* The scheduler's tick, as the other waits count it. */
#define MILLISECONDS_PER_TICK 10U

/* Windows 95's answer to a count of 0 or past the maximum (Q98WAIT2 n0, n65). */
#define ERROR_INVALID_EVENT_COUNT 151U

Thread *waitable_hand_off(WaitQueue *queue)
{
    Thread *waiter;

    while ((waiter = wait_queue_first(queue)) != NULL) {
        bool all = waiter->wait.kind == ThreadWaitMany && waiter->wait.all;

        wait_queue_pop(queue);
        if (!all) {
            scheduler_wake(waiter, WAITABLE_HANDED);
            return waiter;
        }
        scheduler_wake(waiter, WAIT_OBJECT_0);
    }

    return NULL;
}

void waitable_set_event(SharedEvent *event)
{
    Thread *waiter;

    if (event->manual_reset) {
        event->signalled = true;
        while ((waiter = wait_queue_pop(&event->waiters)) != NULL) {
            scheduler_wake(waiter, WAIT_OBJECT_0);
        }
    } else if (waitable_hand_off(&event->waiters) == NULL) {
        event->signalled = true;
    }
}

/*
 * A handle Windows 95 waits on, or false for one it answers 6 for. The
 * pseudo-handles of the calling process and thread are waited on and never
 * signalled (Q98WAIT2 self, selfthr), while INVALID_HANDLE_VALUE, which is
 * not Windows 95's process pseudo-handle, names nothing (minus1).
 */
static bool waitable_find(DWORD handle, Waitable *out)
{
    ProcessHandles *handles = process_handles();
    SharedObject *event = handle_table_find_object(handles, handle, Win32HandleEvent);

    if (event != NULL) {
        *out = (Waitable) {WaitableEvent, event, &event->as.event.waiters};
        return true;
    }

    SharedObject *mutex = handle_table_find_object(handles, handle, Win32HandleMutex);

    if (mutex != NULL) {
        *out = (Waitable) {WaitableMutex, mutex, &mutex->as.mutex.waiters};
        return true;
    }

    SharedObject *change = handle_table_find_object(handles, handle, Win32HandleChange);

    if (change != NULL) {
        *out = (Waitable) {WaitableChange, change, &change->as.change.waiters};
        return true;
    }

    SharedObject *semaphore = handle_table_find_object(handles, handle, Win32HandleSemaphore);

    if (semaphore != NULL) {
        *out = (Waitable) {WaitableSemaphore, semaphore, &semaphore->as.semaphore.waiters};
        return true;
    }

    Win32Process *process = handle == K32_PSEUDO_PROCESS
                                ? process_current()
                                : handle_table_find_process(handles, handle);

    if (process != NULL) {
        *out = (Waitable) {WaitableProcess, process, process_ended_queue(process)};
        return true;
    }

    Thread *thread =
        handle == K32_PSEUDO_THREAD ? thread_current() : handle_table_find_thread(handles, handle);

    if (thread != NULL) {
        *out = (Waitable) {WaitableThread, thread, &thread->ended};
        return true;
    }

    Console *console = k32_console_input(handle);

    if (console != NULL) {
        *out = (Waitable) {WaitableConsole, console, &console->readers};
        return true;
    }

    return false;
}

static bool waitable_ready(const Waitable *waitable)
{
    switch (waitable->kind) {
    case WaitableEvent:
        return ((const SharedObject *) waitable->object)->as.event.signalled;
    case WaitableMutex: {
        uint32_t owner = ((const SharedObject *) waitable->object)->as.mutex.owner;

        return owner == 0 || owner == thread_current()->tid;
    }
    case WaitableSemaphore:
        return ((const SharedObject *) waitable->object)->as.semaphore.count > 0;
    case WaitableChange:
        return ((const SharedObject *) waitable->object)->as.change.pending != 0;
    case WaitableProcess:
        return !process_running(waitable->object);
    case WaitableThread:
        return ((const Thread *) waitable->object)->state == ThreadTerminated;
    case WaitableConsole:
    default:
        return console_input_count(&((const Console *) waitable->object)->input) != 0;
    }
}

static void waitable_take(const Waitable *waitable)
{
    SharedObject *object = waitable->object;

    switch (waitable->kind) {
    case WaitableEvent:
        if (!object->as.event.manual_reset) {
            object->as.event.signalled = false;
        }
        break;
    case WaitableMutex:
        object->as.mutex.owner = thread_current()->tid;
        object->as.mutex.recursion++;
        break;
    case WaitableSemaphore:
        object->as.semaphore.count--;
        break;
    default:
        break;
    }
}

static bool waitable_shared(const Waitable *waitable)
{
    return waitable->kind == WaitableEvent || waitable->kind == WaitableMutex ||
           waitable->kind == WaitableSemaphore || waitable->kind == WaitableChange;
}

void waitable_hold(const WaitMany *many)
{
    for (uint32_t i = 0; i < many->count; i++) {
        if (waitable_shared(&many->waitables[i])) {
            shared_objects_hold(many->waitables[i].object);
        } else if (many->waitables[i].kind == WaitableConsole) {
            console_hold(many->waitables[i].object);
        } else if (many->waitables[i].kind == WaitableProcess) {
            process_hold(many->waitables[i].object);
        }
    }
}

void waitable_release(void *context)
{
    const WaitMany *many = context;

    for (uint32_t i = 0; i < many->count; i++) {
        if (waitable_shared(&many->waitables[i])) {
            shared_objects_release(shared_objects_machine(), many->waitables[i].object);
        } else if (many->waitables[i].kind == WaitableConsole) {
            console_release(many->waitables[i].object);
        } else if (many->waitables[i].kind == WaitableProcess) {
            process_drop(many->waitables[i].object);
        }
    }
}

/*
 * The lowest index that is signalled for a wait for any, taken; 0 when
 * every one is for a wait for all, each taken; or WAIT_TIMEOUT. Nothing is
 * taken when a wait for all cannot have them all (Q98WAIT2 auto_all2).
 */
uint32_t waitable_try(const WaitMany *many, bool all)
{
    for (uint32_t i = 0; i < many->count; i++) {
        bool ready = waitable_ready(&many->waitables[i]);

        if (!all && ready) {
            waitable_take(&many->waitables[i]);
            return WAIT_OBJECT_0 + i;
        }
        if (all && !ready) {
            return WAIT_TIMEOUT;
        }
    }

    if (!all) {
        return WAIT_TIMEOUT;
    }
    for (uint32_t i = 0; i < many->count; i++) {
        waitable_take(&many->waitables[i]);
    }

    return WAIT_OBJECT_0;
}

static uint32_t wait_many_ticks(DWORD milliseconds)
{
    if (milliseconds == INFINITE) {
        return THREAD_NO_DEADLINE;
    }

    return milliseconds / MILLISECONDS_PER_TICK +
           (milliseconds % MILLISECONDS_PER_TICK != 0 ? 1 : 0);
}

bool waitable_prepare(const uint32_t *handles, uint32_t count, WaitMany *many)
{
    many->count = count;
    for (uint32_t i = 0; i < count; i++) {
        if (!waitable_find(handles[i], &many->waitables[i])) {
            thread_set_last_error(ERROR_INVALID_HANDLE);
            return false;
        }
    }
    for (uint32_t i = 0; i < count; i++) {
        for (uint32_t j = 0; j < i; j++) {
            if (many->waitables[i].object == many->waitables[j].object) {
                thread_set_last_error(ERROR_INVALID_PARAMETER);
                return false;
            }
        }
    }

    return true;
}

bool k32_queued_calls_run(void)
{
    bool made = false;
    uint32_t routine;
    uint32_t argument;

    while (thread_call_take(&routine, &argument)) {
        uint32_t nothing;

        made = true;
        if (!process_call_user(routine, &argument, 1, &nothing)) {
            break;
        }
    }

    return made;
}

/*
 * Windows 95 checks the count, then every handle, then that no object is
 * named twice, by one handle or by two, before it looks at any state
 * (Q98WAIT2 set_bad, dup_any, dupx_all). A wait for any answers the lowest
 * index signalled; a signal handed to it while it waits is its own, at that
 * index. The last error is left as it was unless the call fails.
 *
 * An alertable wait makes the calls queued to its thread instead, before it
 * looks at its objects or as soon as one comes, and takes none of them
 * (Q100SYNC wait_set, many_set). That it checks its handles first is
 * PROVISIONAL.
 */
static DWORD wait_many(const DWORD *handles, uint32_t nCount, bool all, DWORD dwMilliseconds,
                       bool alertable)
{
    WaitMany many;

    if (!waitable_prepare(handles, nCount, &many)) {
        return WAIT_FAILED;
    }
    if (alertable && k32_queued_calls_run()) {
        return WAIT_IO_COMPLETION;
    }

    DWORD result = waitable_try(&many, all);

    if (result != WAIT_TIMEOUT || dwMilliseconds == 0) {
        return result;
    }

    uint32_t ticks = wait_many_ticks(dwMilliseconds);
    uint32_t deadline = scheduler_ticks() + ticks;
    WaitBlock blocks[WAIT_MANY_MAX];
    WaitQueue *queues[WAIT_MANY_MAX];

    for (uint32_t i = 0; i < nCount; i++) {
        queues[i] = many.waitables[i].queue;
    }

    waitable_hold(&many);
    thread_set_alertable(alertable);
    for (;;) {
        uint32_t left = ticks;

        if (ticks != THREAD_NO_DEADLINE) {
            left = deadline - scheduler_ticks();
            if ((int32_t) left <= 0) {
                break;
            }
        }
        if (!thread_wait_for_many(blocks, queues, nCount, all, left, &many, waitable_release)) {
            break;
        }
        if (thread_current()->wait.result == WAITABLE_HANDED) {
            result = WAIT_OBJECT_0 + wait_queue_taken_by(thread_current());
            break;
        }
        if (thread_current()->wait.result == THREAD_CALLED) {
            break;
        }
        result = waitable_try(&many, all);
        if (result != WAIT_TIMEOUT) {
            break;
        }
    }
    thread_set_alertable(false);
    waitable_release(&many);

    return result == WAIT_TIMEOUT && alertable && k32_queued_calls_run() ? WAIT_IO_COMPLETION
                                                                         : result;
}

DWORD WINAPI k32_WaitForMultipleObjectsEx(DWORD nCount, const DWORD *lpHandles, BOOL bWaitAll,
                                          DWORD dwMilliseconds, BOOL bAlertable)
{
    if (nCount == 0 || nCount > WAIT_MANY_MAX) {
        thread_set_last_error(ERROR_INVALID_EVENT_COUNT);
        return WAIT_FAILED;
    }

    DWORD handles[WAIT_MANY_MAX];

    if (!process_copy_in(handles, lpHandles, nCount * sizeof(DWORD))) {
        thread_set_last_error(ERROR_NOACCESS);
        return WAIT_FAILED;
    }

    return wait_many(handles, nCount, bWaitAll != FALSE, dwMilliseconds, bAlertable != FALSE);
}

DWORD WINAPI k32_WaitForMultipleObjects(DWORD nCount, const DWORD *lpHandles, BOOL bWaitAll,
                                        DWORD dwMilliseconds)
{
    return k32_WaitForMultipleObjectsEx(nCount, lpHandles, bWaitAll, dwMilliseconds, FALSE);
}

uint32_t waitable_wait_one(uint32_t handle, uint32_t milliseconds)
{
    return wait_many(&handle, 1, false, milliseconds, false);
}

DWORD WINAPI k32_WaitForSingleObjectEx(DWORD hHandle, DWORD dwMilliseconds, BOOL bAlertable)
{
    if (bAlertable == FALSE) {
        return k32_WaitForSingleObject(hHandle, dwMilliseconds);
    }

    return wait_many(&hHandle, 1, false, dwMilliseconds, true);
}
