/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "execution_context.h"

#include "cpu.h"
#include "paging.h"
#include "process.h"
#include "thread.h"

/*
 * Module state rather than a context passed around: the Win32 entry points
 * that need the current process are reached through the IAT, the scheduler
 * switch and the trap paths, none of which has an argument to carry it.
 */
static Win32Process *loaded;
static Win32Process *impersonated;

Win32Process *process_current(void)
{
    const Thread *thread = thread_current();

    if (thread != NULL && thread->state == ThreadRunning) {
        return thread->process;
    }

    return impersonated;
}

/*
 * CR3, paging's record of it and this one's change together, with interrupts
 * off: a thread switched away between them would leave the next one, and
 * itself when it comes back, with a space and a record that disagree (ADR-353).
 */
void execution_context_load_space(Win32Process *process)
{
    VmSpace *space = process != NULL ? process_vm_space(process) : paging_kernel_space();

    if (space == NULL) {
        return;
    }

    uint32_t flags = cpu_interrupts_save();

    if (paging_active_space() != space) {
        paging_activate(space);
    }

    loaded = process;

    cpu_interrupts_restore(flags);
}

/* Read back from CR3's owner, so a directory loaded by hand is never mistaken. */
Win32Process *execution_context_loaded(void)
{
    if (loaded != NULL && process_vm_space(loaded) == paging_active_space()) {
        return loaded;
    }

    return NULL;
}

void execution_context_forget(const Win32Process *process)
{
    if (impersonated == process) {
        impersonated = NULL;
    }

    if (loaded == process) {
        uint32_t flags = cpu_interrupts_save();

        paging_activate(paging_kernel_space());
        loaded = NULL;

        cpu_interrupts_restore(flags);
    }
}

void execution_context_save(VmSpace **space_out, Win32Process **loaded_out)
{
    uint32_t flags = cpu_interrupts_save();

    *space_out = paging_active_space();
    *loaded_out = loaded;

    cpu_interrupts_restore(flags);
}

bool execution_context_restore(VmSpace *space, Win32Process *process)
{
    uint32_t flags = cpu_interrupts_save();
    bool other = paging_active_space() != space;

    paging_activate(space);
    loaded = process;

    cpu_interrupts_restore(flags);

    return other;
}

void execution_context_impersonate(Win32Process *process)
{
    impersonated = process;

    if (process != NULL) {
        execution_context_load_space(process);
    }
}
