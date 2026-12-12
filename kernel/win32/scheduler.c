/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "scheduler.h"

#include <stddef.h>

#include "cpu.h"
#include "fpu.h"
#include "gdt.h"
#include "init_services.h"
#include "irq.h"
#include "libk.h"
#include "panic.h"
#include "process.h"
#include "run_queue.h"
#include "thread.h"
#include "wait_queue.h"

/*
 * One CPU, and every change made with interrupts off, so nothing else can be
 * in here at the same time (AVMCCS-A005: the gate entries that reach it carry
 * no context of their own). All-zero is an empty queue.
 */
static RunQueue run_queue;
static SchedulerStats stats;

/* Never reset, unlike the statistics. */
static uint32_t ticks;

/*
 * A tick found a program running: its quantum, one tick (ADR-061), is over,
 * and it gives the CPU up the next time it is about to return to ring 3.
 */
static bool reschedule;

/* Where the controller waits while threads run, and resumes once none can. */
static KernelContext runner_context;

/*
 * The controller is in cpu_idle: every thread left is blocked, and one of
 * them waits for a deadline only the timer can bring (ADR-062).
 */
static bool idling;

static void record(const Thread *next)
{
    stats.trace[stats.switches % SCHEDULER_TRACE_LEN] = next->tid;
    stats.switches++;
}

/*
 * A saved context outside its own kernel stack would resume on someone else's,
 * and nothing after this point could tell. A thread that has ended has nothing
 * left to resume at all.
 */
static void check_resumable(const Thread *next)
{
    if (next->state == ThreadFree || next->state == ThreadTerminated) {
        panic("a thread that has ended was switched to");
    }

    if (next->state == ThreadBlocked) {
        panic("a blocked thread was switched to");
    }

    if (next->context.esp < next->kernel_stack.base ||
        next->context.esp >= next->kernel_stack.top) {
        panic("a thread was resumed with a context outside its kernel stack");
    }
}

/*
 * Eager, on every switch between threads (i386-cpu-contract section 6.2): the
 * thread giving the CPU up keeps its x87 state, and the next one gets its own
 * back or, the first time it runs, a freshly initialized unit, never the state
 * of whoever ran before it. A thread that has ended has nothing to keep.
 */
static void keep_fpu(Thread *prev)
{
    if (prev->state == ThreadTerminated) {
        return;
    }

    fpu_save(&prev->fpu);
    prev->fpu_valid = true;
}

static void load_fpu(const Thread *next)
{
    if (next->fpu_valid) {
        fpu_restore(&next->fpu);
        return;
    }
    fpu_reset();
    if (next->fpu_control != 0) {
        fpu_set_control(next->fpu_control);
    }
}

/*
 * Threads of the same process share its directory, so a switch between them
 * leaves CR3 alone; the next thread of another process gets its process's
 * space loaded (spec section 11.2). What was loaded is compared, not what
 * last ran: the controller may have loaded another process in between, to
 * build it (ADR-064).
 *
 * FS is cleared once the descriptor is in place, so the selector the thread
 * runs with is the one its own frame loads on the way back to ring 3, and not
 * one left over from the thread that ran before it.
 *
 * The controller is not a thread and has no x87 state of its own: whatever
 * thread it last saw leave kept its state then.
 */
static void switch_to(Thread *prev, KernelContext *from, Thread *next)
{
    if ((cpu_read_eflags() & CPU_EFLAGS_INTERRUPT) != 0) {
        panic("a thread switch was made with interrupts on");
    }

    check_resumable(next);
    record(next);

    if (prev != NULL) {
        keep_fpu(prev);
    }

    if (next->process != execution_context_loaded()) {
        execution_context_load_space(next->process);
        stats.space_loads++;
    }

    /* Whatever the last tick meant for the thread before, this one starts afresh. */
    reschedule = false;

    next->state = ThreadRunning;
    thread_make_current(next);
    gdt_clear_thread_selector();
    load_fpu(next);

    context_switch(from, &next->context);
}

/*
 * Each of the scheduler's own changes is one step with interrupts off,
 * whatever state its caller had them in: a thread may call in from kernel
 * code with them on (ADR-353).
 */
void scheduler_add(Thread *thread)
{
    uint32_t flags = cpu_interrupts_save();
    bool queued = run_queue_push(&run_queue, thread);

    cpu_interrupts_restore(flags);

    if (!queued) {
        panic("a thread was queued twice");
    }
}

void scheduler_remove(const Thread *thread)
{
    uint32_t flags = cpu_interrupts_save();

    run_queue_remove(&run_queue, thread);

    cpu_interrupts_restore(flags);
}

static bool (*source_waiting)(void);
static void (*source_route)(void);

void scheduler_set_input_source(bool (*waiting)(void), void (*route)(void))
{
    source_waiting = waiting;
    source_route = route;
}

/*
 * The next thread to run. A reader of the kernel log with more to read is
 * made ready first: the serial line, which feeds the log, also writes from
 * inside the scheduler, so it never wakes anyone itself (ADR-174).
 */
static Thread *pick_next(void)
{
    if (cpu_interrupts_enabled()) {
        panic("the run queue was taken from with interrupts on");
    }

    init_services_wake_readers();

    return run_queue_pop(&run_queue);
}

/*
 * The one place the kernel runs with interrupts on: between two switches, on
 * the controller's own stack, with no work half done. A tick here only moves
 * time on and may end a wait; it never switches, since it did not come from
 * ring 3. Input that arrived while idle is routed here, once interrupts are
 * off again.
 */
static void run_until_none_can(void)
{
    for (;;) {
        Thread *next = pick_next();

        if (next != NULL) {
            stats.starts++;
            switch_to(NULL, &runner_context, next);
            process_collect();
            continue;
        }

        bool input = source_waiting != NULL && source_waiting();

        if (!input && !thread_any_deadline()) {
            return;
        }

        idling = true;
        cpu_idle();
        idling = false;

        if (source_route != NULL) {
            source_route();
        }
    }
}

void scheduler_enter(Thread *thread)
{
    stats.starts++;
    switch_to(NULL, &runner_context, thread);
    run_until_none_can();
}

void scheduler_run(void)
{
    Thread *next = run_queue_pop(&run_queue);

    if (next != NULL) {
        scheduler_enter(next);
    }
}

/*
 * Only a thread that entered the kernel from ring 3, on the stack its state
 * says it enters on, can be switched away from here: that is what keeps a
 * switch from ever landing in the middle of the kernel's own work, whether the
 * thread asked for it or the timer did.
 */
static void rotate(const TrapFrame *frame, uint32_t *counter)
{
    Thread *current = thread_current();

    if (current == NULL || !trap_frame_from_user(frame) ||
        (uint32_t) (uintptr_t) frame + trap_frame_size(frame) != thread_entry_stack()) {
        panic("a thread was switched away from outside its own entry from ring 3");
    }

    Thread *next = pick_next();

    if (next == NULL) {
        return;
    }

    current->state = ThreadReady;
    scheduler_add(current);
    (*counter)++;

    switch_to(current, &current->context, next);
}

void scheduler_yield(const TrapFrame *frame)
{
    uint32_t flags = cpu_interrupts_save();

    rotate(frame, &stats.yields);

    cpu_interrupts_restore(flags);
}

void scheduler_preempt(const TrapFrame *frame)
{
    if (!reschedule) {
        return;
    }

    reschedule = false;
    rotate(frame, &stats.preemptions);
}

void scheduler_block(void)
{
    uint32_t flags = cpu_interrupts_save();

    thread_current()->state = ThreadBlocked;
    stats.blocks++;

    scheduler_leave();

    cpu_interrupts_restore(flags);
}

void scheduler_wake(Thread *thread, uint32_t result)
{
    uint32_t flags = cpu_interrupts_save();

    if (thread->state != ThreadBlocked) {
        panic("a thread that was not blocked was woken");
    }

    /* A wait that timed out is still on its object's queue. */
    wait_queue_leave(thread);
    thread->state = ThreadReady;
    thread->wait.kind = ThreadWaitNone;
    thread->wait.has_deadline = false;
    thread->wait.result = result;
    stats.wakes++;

    scheduler_add(thread);

    cpu_interrupts_restore(flags);
}

void scheduler_time_out(Thread *thread)
{
    thread->wait.timed_out = true;
    stats.timeouts++;

    scheduler_wake(thread, 0);
}

void scheduler_leave(void)
{
    uint32_t flags = cpu_interrupts_save();
    Thread *current = thread_current();
    Thread *next = pick_next();

    if (next != NULL) {
        stats.leaves++;
        switch_to(current, &current->context, next);
    } else {
        keep_fpu(current);
        context_switch(&current->context, &runner_context);
    }

    cpu_interrupts_restore(flags);
}

void scheduler_tick(uint32_t line, void *context, const TrapFrame *frame)
{
    (void) line;
    (void) context;

    ticks++;
    stats.ticks++;

    if (irq_window_is_open()) {
        /*
         * The work in the section may be in the middle of anything but the
         * tick counters, so waits are left alone. The next tick outside one
         * expires them, at most a tick late, since a deadline is a bound
         * (ADR-079). A program's quantum spent in its call is still spent.
         */
        stats.window_ticks++;
        Thread *current = thread_current();
        if (current != NULL && current->state == ThreadRunning) {
            reschedule = true;
        }
        return;
    }

    thread_expire_deadlines(ticks);

    if (!trap_frame_from_user(frame)) {
        if (idling) {
            stats.idle_ticks++;
        } else {
            stats.kernel_ticks++;
        }
        return;
    }

    reschedule = true;
}

uint32_t scheduler_ticks(void)
{
    return ticks;
}

const SchedulerStats *scheduler_stats(void)
{
    return &stats;
}

void scheduler_reset_stats(void)
{
    memset(&stats, 0, sizeof(stats));
}
