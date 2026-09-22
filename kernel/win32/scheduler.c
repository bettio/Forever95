/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "scheduler.h"

#include <stddef.h>

#include "cpu.h"
#include "gdt.h"
#include "libk.h"
#include "panic.h"
#include "run_queue.h"
#include "thread.h"

/*
 * One CPU and a kernel that is never preempted, so nothing else can be in here
 * at the same time (AVMCCS-A005: the gate entries that reach it carry no
 * context of their own). All-zero is an empty queue.
 */
static RunQueue run_queue;
static SchedulerStats stats;

/* Where the controller waits while threads run, and resumes once none can. */
static KernelContext runner_context;

static void record(const Thread *next)
{
    stats.trace[stats.switches % SCHEDULER_TRACE_LEN] = next->tid;
    stats.switches++;
}

/*
 * A saved context outside its own kernel stack would resume on someone else's,
 * and nothing after this point could tell.
 */
static void check_resumable(const Thread *next)
{
    if (next->context.esp < next->kernel_stack.base ||
        next->context.esp >= next->kernel_stack.top) {
        panic("a thread was resumed with a context outside its kernel stack");
    }
}

/* The controller loads a process's space itself before it runs one of its threads. */
static void check_same_process(const Thread *next)
{
    if (thread_current()->process != next->process) {
        panic("a switch between processes was asked for");
    }
}

/*
 * FS is cleared once the descriptor is in place, so the selector the thread
 * runs with is the one its own frame loads on the way back to ring 3, and not
 * one left over from the thread that ran before it.
 */
static void switch_to(KernelContext *from, Thread *next)
{
    if ((cpu_read_eflags() & CPU_EFLAGS_INTERRUPT) != 0) {
        panic("a thread switch was made with interrupts on");
    }

    check_resumable(next);
    record(next);

    next->state = ThreadRunning;
    thread_make_current(next);
    gdt_clear_thread_selector();

    context_switch(from, &next->context);
}

void scheduler_add(Thread *thread)
{
    if (!run_queue_push(&run_queue, thread)) {
        panic("a thread was queued twice");
    }
}

void scheduler_remove(const Thread *thread)
{
    run_queue_remove(&run_queue, thread);
}

void scheduler_enter(Thread *thread)
{
    switch_to(&runner_context, thread);
}

void scheduler_run(void)
{
    Thread *next = run_queue_pop(&run_queue);

    if (next != NULL) {
        scheduler_enter(next);
    }
}

/*
 * Only a thread that entered the gate from ring 3, on the stack its state says
 * it enters on, can be asking: that is what keeps a switch from ever landing in
 * the middle of the kernel's own work.
 */
void scheduler_yield(const TrapFrame *frame)
{
    Thread *current = thread_current();

    if (current == NULL || (TRAP_FRAME_SELECTOR(frame->cs) & 3U) != 3U ||
        (uint32_t) (uintptr_t) frame + sizeof(TrapFrame) != thread_entry_stack()) {
        panic("a yield was asked for from outside a thread's own gate entry");
    }

    Thread *next = run_queue_pop(&run_queue);

    if (next == NULL) {
        return;
    }

    check_same_process(next);
    current->state = ThreadReady;
    scheduler_add(current);
    stats.yields++;

    switch_to(&current->context, next);
}

void scheduler_leave(void)
{
    Thread *current = thread_current();
    Thread *next = run_queue_pop(&run_queue);

    if (next != NULL) {
        check_same_process(next);
        switch_to(&current->context, next);
        return;
    }

    context_switch(&current->context, &runner_context);
}

const SchedulerStats *scheduler_stats(void)
{
    return &stats;
}

void scheduler_reset_stats(void)
{
    memset(&stats, 0, sizeof(stats));
}
