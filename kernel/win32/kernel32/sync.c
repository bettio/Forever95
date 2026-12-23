/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "kernel32.h"

#include "cpu.h"
#include "handle_table.h"
#include "libk.h"
#include "process.h"
#include "scheduler.h"
#include "shared_objects.h"
#include "thread.h"
#include "user_access.h"
#include "waitable.h"

/*
 * A critical section is laid out as Windows 95 lays it out (Q42SYS cs): its
 * state lives in an object of the kernel's, and the program's structure only
 * names it, so every field the program can see stays as Initialize left it
 * through every Enter and Leave. The structure is copied in and never
 * followed (ADR-065), and a pointer that cannot hold one is a fault, as for
 * every void call that is handed a bad pointer (ADR-057).
 */

/*
 * What InitializeCriticalSection leaves in DebugInfo, by which Enter and
 * Delete know a section of theirs.
 */
#define SECTION_DEBUG_INFO 4U

static void load(CRITICAL_SECTION *copy, const CRITICAL_SECTION *section, const char *call)
{
    if (!process_copy_in(copy, section, sizeof(*copy))) {
        process_abort(call);
    }
}

/* Every field but the two that name the section is 0, before Delete and after it. */
static void store_name(CRITICAL_SECTION *lpCriticalSection, uint32_t name, const char *call)
{
    CRITICAL_SECTION section;

    memset(&section, 0, sizeof(section));
    section.DebugInfo = name != 0 ? SECTION_DEBUG_INFO : 0;
    section.OwningThread = name;

    if (!process_copy_out(lpCriticalSection, &section, sizeof(section))) {
        process_abort(call);
    }
}

/*
 * A structure that names a live section of its own has that one deleted first,
 * and a section that cannot be had raises an access violation (PROVISIONAL).
 */
static void initialize(CRITICAL_SECTION *lpCriticalSection, const char *call)
{
    CRITICAL_SECTION section;
    uint32_t address = (uint32_t) (uintptr_t) lpCriticalSection;

    load(&section, lpCriticalSection, call);

    if (section.DebugInfo == SECTION_DEBUG_INFO &&
        thread_section_is(section.OwningThread, address)) {
        (void) thread_section_delete(section.OwningThread);
    }

    uint32_t name = thread_section_create(address);

    if (name == 0) {
        process_raise(EXCEPTION_ACCESS_VIOLATION);
    }

    store_name(lpCriticalSection, name, call);
}

void WINAPI k32_InitializeCriticalSection(CRITICAL_SECTION *lpCriticalSection)
{
    initialize(lpCriticalSection, "InitializeCriticalSection");
}

/* Windows 95 makes the section anew, owner and waiters gone (Q42SYS reinit). */
void WINAPI k32_ReinitializeCriticalSection(CRITICAL_SECTION *lpCriticalSection)
{
    initialize(lpCriticalSection, "ReinitializeCriticalSection");
}

/* A structure that names no section of the process's is an access violation there and here. */
void WINAPI k32_EnterCriticalSection(CRITICAL_SECTION *lpCriticalSection)
{
    CRITICAL_SECTION section;

    load(&section, lpCriticalSection, "EnterCriticalSection");

    if (section.DebugInfo != SECTION_DEBUG_INFO || !thread_section_enter(section.OwningThread)) {
        process_raise(EXCEPTION_ACCESS_VIOLATION);
    }
}

/* Windows 95's Leave just returns when the structure names no section. */
void WINAPI k32_LeaveCriticalSection(CRITICAL_SECTION *lpCriticalSection)
{
    CRITICAL_SECTION section;

    load(&section, lpCriticalSection, "LeaveCriticalSection");

    if (section.DebugInfo == SECTION_DEBUG_INFO) {
        thread_section_leave(section.OwningThread);
    }
}

/* The owner and the name go (Q42SYS deleted), so a later Leave finds nothing to leave. */
void WINAPI k32_DeleteCriticalSection(CRITICAL_SECTION *lpCriticalSection)
{
    CRITICAL_SECTION section;

    load(&section, lpCriticalSection, "DeleteCriticalSection");

    if (section.DebugInfo != SECTION_DEBUG_INFO || !thread_section_delete(section.OwningThread)) {
        process_raise(EXCEPTION_ACCESS_VIOLATION);
    }

    store_name(lpCriticalSection, 0, "DeleteCriticalSection");
}

/*
 * Windows 95 has no XADD to lean on (it runs on a 386), so its increment and
 * decrement answer only the sign of the new value: 1, 0 or -1, wrapping as
 * the hardware does (Q42SYS il). The copy in, the change and the copy out are
 * one step with interrupts off, so neither another call nor another thread's
 * own LOCK INC on the same value comes between them (ADR-353). A value the
 * program cannot reach faults there, and ends the process here.
 */
static LONG sign_of(LONG value)
{
    if (value > 0) {
        return 1;
    }

    return value < 0 ? -1 : 0;
}

static LONG add_to(LONG *addend, uint32_t delta, const char *call)
{
    LONG value = 0;
    uint32_t flags = cpu_interrupts_save();
    bool done = process_copy_in(&value, addend, sizeof(value));

    if (done) {
        value = (LONG) ((uint32_t) value + delta);
        done = process_copy_out(addend, &value, sizeof(value));
    }

    cpu_interrupts_restore(flags);

    if (!done) {
        process_abort(call);
    }

    return sign_of(value);
}

LONG WINAPI k32_InterlockedIncrement(LONG *lpAddend)
{
    return add_to(lpAddend, 1U, "InterlockedIncrement");
}

LONG WINAPI k32_InterlockedDecrement(LONG *lpAddend)
{
    return add_to(lpAddend, 0xFFFFFFFFU, "InterlockedDecrement");
}

/* XCHG is a 386 instruction, so this one answers the old value itself (Q42SYS xchg). */
LONG WINAPI k32_InterlockedExchange(LONG *Target, LONG Value)
{
    LONG old = 0;
    uint32_t flags = cpu_interrupts_save();
    bool done = process_copy_in(&old, Target, sizeof(old)) &&
                process_copy_out(Target, &Value, sizeof(Value));

    cpu_interrupts_restore(flags);

    if (!done) {
        process_abort("InterlockedExchange");
    }

    return old;
}

/*
 * A name is one of the machine's: any process that gives it opens the same
 * object. A name too long to be one, or one an object of another type has,
 * is refused (PROVISIONAL, as Windows NT answers: Windows 95's answers are
 * not measured yet).
 */
static SharedObject *open_named(shared_object_type_t type, const char *lpName, bool *existed)
{
    char name[SHARED_OBJECT_NAME_SIZE] = "";
    SharedObject *object;

    if (lpName != NULL) {
        switch (process_user_string(name, sizeof(name), lpName)) {
        case UserAccessOk:
            break;
        case UserAccessTooLong:
            thread_set_last_error(ERROR_FILENAME_EXCED_RANGE);
            return NULL;
        case UserAccessFault:
        default:
            thread_set_last_error(ERROR_NOACCESS);
            return NULL;
        }
    }

    switch (shared_objects_open(shared_objects_machine(), type, name, &object, existed)) {
    case SharedObjectsOk:
        return object;
    case SharedObjectsWrongType:
        thread_set_last_error(ERROR_INVALID_HANDLE);
        return NULL;
    case SharedObjectsNameTooLong:
        thread_set_last_error(ERROR_FILENAME_EXCED_RANGE);
        return NULL;
    case SharedObjectsFull:
    default:
        thread_set_last_error(ERROR_NOT_ENOUGH_MEMORY);
        return NULL;
    }
}

/* Windows 95 sets the last error either way (Q58REG notify_fn: err=0). */
static DWORD add_named_handle(win32_handle_type_t type, SharedObject *object,
                              const void *attributes, bool existed)
{
    uint32_t handle = handle_table_add(process_handles(), type, object);

    if (handle == WIN32_HANDLE_NONE) {
        shared_objects_release(shared_objects_machine(), object);
        thread_set_last_error(ERROR_NOT_ENOUGH_MEMORY);
        return 0;
    }
    handle_table_set_inheritable(process_handles(), handle, k32_inherit_requested(attributes));
    thread_set_last_error(existed ? ERROR_ALREADY_EXISTS : ERROR_SUCCESS);

    return handle;
}

/*
 * An existing object of the name, held for a new handle, whatever access is
 * asked. NULL, "", a name too long to be one and a name no object has, in
 * that case, answer ERROR_INVALID_NAME, and a name an object of another
 * type has ERROR_INVALID_HANDLE (Q100SYNC open, len). A name that cannot be
 * read answers ERROR_INVALID_PARAMETER, as a Create's does (namebad;
 * PROVISIONAL for an Open).
 */
static DWORD open_existing(shared_object_type_t type, win32_handle_type_t handle_type,
                           BOOL bInheritHandle, const char *lpName)
{
    char name[SHARED_OBJECT_NAME_SIZE] = "";

    if (lpName != NULL) {
        switch (process_user_string(name, sizeof(name), lpName)) {
        case UserAccessOk:
            break;
        case UserAccessTooLong:
            name[0] = '\0';
            break;
        case UserAccessFault:
        default:
            thread_set_last_error(ERROR_INVALID_PARAMETER);
            return 0;
        }
    }

    SharedObject *object = shared_objects_find(shared_objects_machine(), type, name);

    if (object == NULL) {
        thread_set_last_error(shared_objects_named(shared_objects_machine(), name)
                                  ? ERROR_INVALID_HANDLE
                                  : ERROR_INVALID_NAME);
        return 0;
    }

    uint32_t handle = handle_table_add(process_handles(), handle_type, object);

    if (handle == WIN32_HANDLE_NONE) {
        shared_objects_release(shared_objects_machine(), object);
        thread_set_last_error(ERROR_NOT_ENOUGH_MEMORY);
        return 0;
    }
    handle_table_set_inheritable(process_handles(), handle, bInheritHandle != FALSE);

    return handle;
}

DWORD WINAPI k32_CreateEventA(const void *lpEventAttributes, BOOL bManualReset, BOOL bInitialState,
                              const char *lpName)
{
    bool existed;
    SharedObject *object = open_named(SharedObjectEvent, lpName, &existed);

    if (object == NULL) {
        return 0;
    }
    if (!existed) {
        object->as.event.manual_reset = bManualReset != FALSE;
        object->as.event.signalled = bInitialState != FALSE;
        wait_queue_init(&object->as.event.waiters);
    }

    return add_named_handle(Win32HandleEvent, object, lpEventAttributes, existed);
}

static SharedObject *event_of(DWORD hEvent)
{
    SharedObject *object = handle_table_find_object(process_handles(), hEvent, Win32HandleEvent);

    if (object == NULL) {
        thread_set_last_error(ERROR_INVALID_HANDLE);
    }

    return object;
}

/*
 * A manual-reset event lets every waiter go and stays set. An automatic one
 * goes to the longest waiter, or stays set for the next wait when there is
 * none: either way one wait takes the signal.
 */
BOOL WINAPI k32_SetEvent(DWORD hEvent)
{
    SharedObject *object = event_of(hEvent);

    if (object == NULL) {
        return FALSE;
    }

    SharedEvent *event = &object->as.event;
    Thread *waiter;

    if (event->manual_reset) {
        event->signalled = true;
        while ((waiter = wait_queue_pop(&event->waiters)) != NULL) {
            scheduler_wake(waiter, WAIT_OBJECT_0);
        }
    } else if (waitable_hand_off(&event->waiters) == NULL) {
        event->signalled = true;
    }

    return TRUE;
}

BOOL WINAPI k32_ResetEvent(DWORD hEvent)
{
    SharedObject *object = event_of(hEvent);

    if (object == NULL) {
        return FALSE;
    }

    object->as.event.signalled = false;

    return TRUE;
}

/* OVERLAPPED, as a program has it: what came of the call, how many bytes, and the event told. */
typedef struct
{
    uint32_t internal;
    uint32_t internal_high;
    uint32_t offset;
    uint32_t offset_high;
    uint32_t event;
} Overlapped;

typedef struct
{
    DWORD event_handle;
    const SharedObject *event;
} OverlappedCall;

static DWORD overlapped_examine(const Win32HandleEntry *entry, const void *structure,
                                const DWORD *count, OverlappedCall *call)
{
    Overlapped request;

    if (entry == NULL) {
        return ERROR_INVALID_HANDLE;
    }

    if (!process_user_writable(count, sizeof(*count)) ||
        !process_copy_in(&request, structure, sizeof(request))) {
        return ERROR_INVALID_PARAMETER;
    }

    call->event_handle = request.event;
    call->event = event_of(request.event);

    return (call->event == NULL) ? ERROR_INVALID_PARAMETER : 0U;
}

static void overlapped_wait(const OverlappedCall *call, const void *structure, DWORD *count)
{
    Overlapped finished;

    /* The count is final only once the event has come, so the structure is read after the wait. */
    if (k32_WaitForSingleObject(call->event_handle, INFINITE) == WAIT_OBJECT_0 &&
        process_copy_in(&finished, structure, sizeof(finished))) {
        (void) process_copy_out(count, &finished.internal_high, sizeof(finished.internal_high));
    }
}

static DWORD overlapped_poll(const OverlappedCall *call, const void *structure, DWORD *count)
{
    bool signalled = call->event->as.event.signalled;
    Overlapped current;

    /* The call may end at any moment. Reading the structure after the event makes sure that a
       set event is never answered with a count from before it. */
    if (!process_copy_in(&current, structure, sizeof(current))) {
        return ERROR_INVALID_PARAMETER;
    }

    if (current.internal != 0U) {
        uint32_t transferred = signalled ? current.internal_high : 0U;

        (void) process_copy_out(count, &transferred, sizeof(transferred));
    }

    return signalled ? 0U : ERROR_IO_INCOMPLETE;
}

/*
 * The result of a call that was still going on when it returned, which only a
 * socket's can be: the event in its structure says when it is over, and the
 * structure how much was moved (Q114HND, came). PROVISIONAL: every other answer,
 * the 0 for any other handle among them, which comes without an error.
 */
BOOL WINAPI k32_GetOverlappedResult(DWORD hFile, const void *lpOverlapped,
                                    DWORD *lpNumberOfBytesTransferred, BOOL bWait)
{
    const Win32HandleEntry *entry = handle_table_find(process_handles(), hFile);
    OverlappedCall call;
    DWORD error;

    /* Only sockets have calls that go on beside the program. Any other handle is refused
       without an error, so it cannot go through the examination. */
    if (entry != NULL && entry->type != Win32HandleSocket) {
        return FALSE;
    }

    error = overlapped_examine(entry, lpOverlapped, lpNumberOfBytesTransferred, &call);
    if (error == 0U) {
        if (bWait) {
            overlapped_wait(&call, lpOverlapped, lpNumberOfBytesTransferred);
        } else {
            error = overlapped_poll(&call, lpOverlapped, lpNumberOfBytesTransferred);
        }
    }

    if (error != 0U) {
        thread_set_last_error(error);
        return FALSE;
    }

    return TRUE;
}

/*
 * A pulse lets go of the waiters there are now and leaves the event reset:
 * every one of them for a manual-reset event, the longest waiter for an
 * automatic one. Each is handed the event, since a WaitForMultipleObjects
 * that looked at it again would find it reset. One waiting for all of its
 * objects is woken to look again, as SetEvent wakes it, and so finds this
 * one reset (PROVISIONAL). MsgWaitForMultipleObjects looks at its objects
 * each tick rather than waiting on them, and misses a pulse between two
 * looks (PROVISIONAL).
 */
BOOL WINAPI k32_PulseEvent(DWORD hEvent)
{
    SharedObject *object = event_of(hEvent);

    if (object == NULL) {
        return FALSE;
    }

    SharedEvent *event = &object->as.event;

    if (event->manual_reset) {
        Thread *waiter;

        while ((waiter = wait_queue_pop(&event->waiters)) != NULL) {
            bool all = waiter->wait.kind == ThreadWaitMany && waiter->wait.all;

            scheduler_wake(waiter, all ? WAIT_OBJECT_0 : WAITABLE_HANDED);
        }
    } else {
        (void) waitable_hand_off(&event->waiters);
    }
    event->signalled = false;

    return TRUE;
}

/*
 * A mutex opened by name keeps its owner: bInitialOwner takes a new one only
 * (PROVISIONAL, as Windows NT does).
 */
DWORD WINAPI k32_CreateMutexA(const void *lpMutexAttributes, BOOL bInitialOwner, const char *lpName)
{
    bool existed;
    SharedObject *object = open_named(SharedObjectMutex, lpName, &existed);

    if (object == NULL) {
        return 0;
    }
    if (!existed) {
        object->as.mutex.owner = bInitialOwner ? thread_current()->tid : 0;
        object->as.mutex.recursion = bInitialOwner ? 1 : 0;
        wait_queue_init(&object->as.mutex.waiters);
    }

    return add_named_handle(Win32HandleMutex, object, lpMutexAttributes, existed);
}

DWORD WINAPI k32_OpenEventA(DWORD dwDesiredAccess, BOOL bInheritHandle, const char *lpName)
{
    (void) dwDesiredAccess;

    return open_existing(SharedObjectEvent, Win32HandleEvent, bInheritHandle, lpName);
}

DWORD WINAPI k32_OpenMutexA(DWORD dwDesiredAccess, BOOL bInheritHandle, const char *lpName)
{
    (void) dwDesiredAccess;

    return open_existing(SharedObjectMutex, Win32HandleMutex, bInheritHandle, lpName);
}

/* The waiter the mutex is handed to owns it once; with none waiting it is free. */
static void mutex_free(SharedMutex *mutex)
{
    Thread *next = waitable_hand_off(&mutex->waiters);

    mutex->owner = next != NULL ? next->tid : 0;
    mutex->recursion = next != NULL ? 1 : 0;
}

/*
 * Only the owner releases, once for each time it took the mutex: any other
 * release answers ERROR_NOT_OWNER (Q98WAIT2 free, own, aband). Success
 * leaves the last error alone. A release by another thread while the owner
 * still holds it was never measured, and answers the same: PROVISIONAL.
 */
BOOL WINAPI k32_ReleaseMutex(DWORD hMutex)
{
    SharedObject *object = handle_table_find_object(process_handles(), hMutex, Win32HandleMutex);

    if (object == NULL) {
        thread_set_last_error(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    SharedMutex *mutex = &object->as.mutex;

    if (mutex->owner == 0 || mutex->owner != thread_current()->tid) {
        thread_set_last_error(ERROR_NOT_OWNER);
        return FALSE;
    }
    if (--mutex->recursion == 0) {
        mutex_free(mutex);
    }

    return TRUE;
}

/*
 * A thread that ends owning a mutex leaves it to the next waiter, whose wait
 * answers WAIT_OBJECT_0 + its index as for any other take: Windows 95 never
 * answers WAIT_ABANDONED (Q98WAIT2 mtx_aband, mtx_ab0, mtx_aball).
 */
void k32_mutexes_abandon(uint32_t tid)
{
    SharedObject *object = NULL;

    while ((object = shared_objects_next(shared_objects_machine(), SharedObjectMutex, object)) !=
           NULL) {
        if (object->as.mutex.owner == tid) {
            mutex_free(&object->as.mutex);
        }
    }
}

/* The counts NT checks, refused with ERROR_INVALID_PARAMETER (PROVISIONAL for Windows 95). */
DWORD WINAPI k32_CreateSemaphoreA(const void *lpSemaphoreAttributes, LONG lInitialCount,
                                  LONG lMaximumCount, const char *lpName)
{
    if (lMaximumCount <= 0 || lInitialCount < 0 || lInitialCount > lMaximumCount) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return 0;
    }

    bool existed;
    SharedObject *object = open_named(SharedObjectSemaphore, lpName, &existed);

    if (object == NULL) {
        return 0;
    }
    if (!existed) {
        object->as.semaphore.count = lInitialCount;
        object->as.semaphore.maximum = lMaximumCount;
        wait_queue_init(&object->as.semaphore.waiters);
    }

    return add_named_handle(Win32HandleSemaphore, object, lpSemaphoreAttributes, existed);
}

DWORD WINAPI k32_OpenSemaphoreA(DWORD dwDesiredAccess, BOOL bInheritHandle, const char *lpName)
{
    (void) dwDesiredAccess;

    return open_existing(SharedObjectSemaphore, Win32HandleSemaphore, bInheritHandle, lpName);
}

/*
 * A release past the maximum answers ERROR_INVALID_PARAMETER and leaves the
 * count and *lpPreviousCount as they were (Q98WAIT2 rel2's r3); one that
 * fits writes the count before it, then hands each unit to a waiter, or
 * keeps it, and leaves the last error alone (rel1).
 */
BOOL WINAPI k32_ReleaseSemaphore(DWORD hSemaphore, LONG lReleaseCount, LONG *lpPreviousCount)
{
    SharedObject *object =
        handle_table_find_object(process_handles(), hSemaphore, Win32HandleSemaphore);

    if (object == NULL) {
        thread_set_last_error(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    SharedSemaphore *semaphore = &object->as.semaphore;

    if (lReleaseCount <= 0 || lReleaseCount > semaphore->maximum - semaphore->count) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    LONG previous = semaphore->count;

    if (lpPreviousCount != NULL &&
        !process_copy_out(lpPreviousCount, &previous, sizeof(previous))) {
        thread_set_last_error(ERROR_NOACCESS);
        return FALSE;
    }
    for (LONG i = 0; i < lReleaseCount; i++) {
        if (waitable_hand_off(&semaphore->waiters) == NULL) {
            semaphore->count++;
        }
    }

    return TRUE;
}
