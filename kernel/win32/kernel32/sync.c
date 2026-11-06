/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "kernel32.h"

#include "process.h"
#include "scheduler.h"
#include "thread.h"

/*
 * A critical section is the program's own memory, and all three calls are
 * void: a pointer that cannot hold one is a fault, as for every void call
 * that is handed a bad pointer (ADR-057). Each call copies the section in,
 * works on the copy and copies it back before it blocks or returns, never
 * following the program's pointer (ADR-065). The kernel is never preempted,
 * so no other thread can come between the two copies (spec section 12.3,
 * ADR-062).
 */
static void load(CRITICAL_SECTION *copy, const CRITICAL_SECTION *section, const char *call)
{
    if (!process_copy_in(copy, section, sizeof(*copy))) {
        process_abort(call);
    }
}

static void store(CRITICAL_SECTION *section, const CRITICAL_SECTION *copy, const char *call)
{
    if (!process_copy_out(section, copy, sizeof(*copy))) {
        process_abort(call);
    }
}

void WINAPI k32_InitializeCriticalSection(CRITICAL_SECTION *lpCriticalSection)
{
    CRITICAL_SECTION section;

    section.DebugInfo = 0;
    section.LockCount = -1;
    section.RecursionCount = 0;
    section.OwningThread = 0;
    section.LockSemaphore = 0;
    section.SpinCount = 0;

    store(lpCriticalSection, &section, "InitializeCriticalSection");
}

/*
 * LockCount goes up on every entry and down on every exit, so it is -1 when
 * the section is free and otherwise counts the owner's extra entries and the
 * threads waiting. A thread that has to wait is handed the section by the
 * exit that frees it, and finds itself the owner when it runs again.
 */
void WINAPI k32_EnterCriticalSection(CRITICAL_SECTION *lpCriticalSection)
{
    CRITICAL_SECTION section;
    uint32_t tid = thread_current()->tid;

    load(&section, lpCriticalSection, "EnterCriticalSection");

    section.LockCount++;

    bool waits = false;

    if (section.OwningThread == 0) {
        section.OwningThread = tid;
        section.RecursionCount = 1;
    } else if (section.OwningThread == tid) {
        section.RecursionCount++;
    } else {
        thread_queue_for_section(&section.LockSemaphore);
        waits = true;
    }

    store(lpCriticalSection, &section, "EnterCriticalSection");

    if (waits) {
        scheduler_block();
    }
}

/*
 * Handing the section straight to the thread that has waited longest keeps
 * the order fair, and means a woken waiter never has to try again. A thread
 * that does not own the section changes nothing.
 */
void WINAPI k32_LeaveCriticalSection(CRITICAL_SECTION *lpCriticalSection)
{
    CRITICAL_SECTION section;

    load(&section, lpCriticalSection, "LeaveCriticalSection");

    if (section.OwningThread != thread_current()->tid || section.RecursionCount <= 0) {
        return;
    }

    section.LockCount--;
    section.RecursionCount--;

    Thread *next = NULL;

    if (section.RecursionCount == 0) {
        next = thread_take_section_waiter(&section.LockSemaphore);
        section.OwningThread = next != NULL ? next->tid : 0;
        section.RecursionCount = next != NULL ? 1 : 0;
    }

    store(lpCriticalSection, &section, "LeaveCriticalSection");

    if (next != NULL) {
        scheduler_wake(next, 0);
    }
}

/*
 * Windows 95 clears the owner when a section is deleted (Q42SYS), so an
 * owner's later Leave finds nothing to leave. A section threads still wait
 * for is left as it is: they are handed it as before, since deleting it under
 * them is the program's error and a stranded waiter would never run again.
 */
void WINAPI k32_DeleteCriticalSection(CRITICAL_SECTION *lpCriticalSection)
{
    CRITICAL_SECTION section;

    load(&section, lpCriticalSection, "DeleteCriticalSection");
    if (section.LockSemaphore != 0) {
        return;
    }
    section.DebugInfo = 0;
    section.LockCount = -1;
    section.RecursionCount = 0;
    section.OwningThread = 0;
    store(lpCriticalSection, &section, "DeleteCriticalSection");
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
