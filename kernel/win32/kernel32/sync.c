/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "kernel32.h"

#include "handle_table.h"
#include "libk.h"
#include "process.h"
#include "scheduler.h"
#include "shared_objects.h"
#include "thread.h"
#include "user_access.h"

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
 * the hardware does (Q42SYS il). The kernel is never preempted, so the copy
 * in, the change and the copy out are one step to every other thread. A
 * value the program cannot reach faults there, and ends the process here.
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
    LONG value;

    if (!process_copy_in(&value, addend, sizeof(value))) {
        process_abort(call);
    }

    value = (LONG) ((uint32_t) value + delta);

    if (!process_copy_out(addend, &value, sizeof(value))) {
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
    LONG old;

    if (!process_copy_in(&old, Target, sizeof(old)) ||
        !process_copy_out(Target, &Value, sizeof(Value))) {
        process_abort("InterlockedExchange");
    }

    return old;
}

/*
 * An event's name is one of the machine's: any process that gives it opens
 * the same event. A name too long to be one, or one an object of another
 * type has, is refused (PROVISIONAL, as Windows NT answers: Windows 95's
 * answers are not measured yet).
 */
DWORD WINAPI k32_CreateEventA(const void *lpEventAttributes, BOOL bManualReset, BOOL bInitialState,
                              const char *lpName)
{
    char name[SHARED_OBJECT_NAME_SIZE] = "";
    SharedObject *object;
    bool existed;

    if (lpName != NULL) {
        switch (process_user_string(name, sizeof(name), lpName)) {
        case UserAccessOk:
            break;
        case UserAccessTooLong:
            thread_set_last_error(ERROR_FILENAME_EXCED_RANGE);
            return 0;
        case UserAccessFault:
        default:
            thread_set_last_error(ERROR_NOACCESS);
            return 0;
        }
    }

    switch (
        shared_objects_open(shared_objects_machine(), SharedObjectEvent, name, &object, &existed)) {
    case SharedObjectsOk:
        break;
    case SharedObjectsWrongType:
        thread_set_last_error(ERROR_INVALID_HANDLE);
        return 0;
    case SharedObjectsNameTooLong:
        thread_set_last_error(ERROR_FILENAME_EXCED_RANGE);
        return 0;
    case SharedObjectsFull:
    default:
        thread_set_last_error(ERROR_NOT_ENOUGH_MEMORY);
        return 0;
    }

    if (!existed) {
        object->as.event.manual_reset = bManualReset != FALSE;
        object->as.event.signalled = bInitialState != FALSE;
        wait_queue_init(&object->as.event.waiters);
    }

    uint32_t handle = handle_table_add(process_handles(), Win32HandleEvent, object);

    if (handle == WIN32_HANDLE_NONE) {
        shared_objects_release(shared_objects_machine(), object);
        thread_set_last_error(ERROR_NOT_ENOUGH_MEMORY);
        return 0;
    }
    handle_table_set_inheritable(process_handles(), handle,
                                 k32_inherit_requested(lpEventAttributes));

    /* Windows 95 sets the last error either way (Q58REG notify_fn: err=0). */
    thread_set_last_error(existed ? ERROR_ALREADY_EXISTS : ERROR_SUCCESS);

    return handle;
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
    } else if ((waiter = wait_queue_pop(&event->waiters)) != NULL) {
        scheduler_wake(waiter, WAIT_OBJECT_0);
    } else {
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
