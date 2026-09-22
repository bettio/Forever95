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
 * that is handed a bad pointer (ADR-057). The kernel is never preempted, so
 * each call reads and writes the section in one step no other thread can
 * come between (spec section 12.3, ADR-062).
 */
static CRITICAL_SECTION *checked(CRITICAL_SECTION *section, const char *call)
{
    if (!process_user_writable(section, sizeof(*section))) {
        process_abort(call);
    }

    return section;
}

void WINAPI k32_InitializeCriticalSection(CRITICAL_SECTION *lpCriticalSection)
{
    CRITICAL_SECTION *section = checked(lpCriticalSection, "InitializeCriticalSection");

    section->DebugInfo = 0;
    section->LockCount = -1;
    section->RecursionCount = 0;
    section->OwningThread = 0;
    section->LockSemaphore = 0;
    section->SpinCount = 0;
}

/*
 * LockCount goes up on every entry and down on every exit, so it is -1 when
 * the section is free and otherwise counts the owner's extra entries and the
 * threads waiting. A thread that has to wait is handed the section by the
 * exit that frees it, and finds itself the owner when it runs again.
 */
void WINAPI k32_EnterCriticalSection(CRITICAL_SECTION *lpCriticalSection)
{
    CRITICAL_SECTION *section = checked(lpCriticalSection, "EnterCriticalSection");
    uint32_t tid = thread_current()->tid;

    section->LockCount++;

    if (section->OwningThread == 0) {
        section->OwningThread = tid;
        section->RecursionCount = 1;
        return;
    }

    if (section->OwningThread == tid) {
        section->RecursionCount++;
        return;
    }

    thread_wait_for_section((uint32_t) (uintptr_t) section);
}

/*
 * Handing the section straight to the thread that has waited longest keeps
 * the order fair, and means a woken waiter never has to try again. A thread
 * that does not own the section changes nothing.
 */
void WINAPI k32_LeaveCriticalSection(CRITICAL_SECTION *lpCriticalSection)
{
    CRITICAL_SECTION *section = checked(lpCriticalSection, "LeaveCriticalSection");

    if (section->OwningThread != thread_current()->tid || section->RecursionCount <= 0) {
        return;
    }

    section->LockCount--;
    section->RecursionCount--;

    if (section->RecursionCount > 0) {
        return;
    }

    Thread *next = thread_first_section_waiter(process_current(), (uint32_t) (uintptr_t) section);

    if (next == NULL) {
        section->OwningThread = 0;
        return;
    }

    section->OwningThread = next->tid;
    section->RecursionCount = 1;
    scheduler_wake(next, 0);
}
