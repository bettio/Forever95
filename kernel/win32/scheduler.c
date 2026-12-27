/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "scheduler.h"

#include <stddef.h>

#include "component_irq.h"
#include "component_time.h"
#include "cpu.h"
#include "cpu_tsc.h"
#include "deadlines.h"
#include "fpu.h"
#include "gdt.h"
#include "init_services.h"
#include "irq.h"
#include "kernel_lock.h"
#include "libk.h"
#include "panic.h"
#include "pic.h"
#include "pit.h"
#include "process.h"
#include "run_queue.h"
#include "thread.h"
#include "wait_queue.h"

#ifdef CONFIG_GUI
#include "served.h"
#include "user32.h"
#endif

/*
 * One CPU, and every change made with interrupts off, so nothing else can be
 * in here at the same time (AVMCCS-A005: the gate entries that reach it carry
 * no context of their own). All-zero is an empty queue.
 */
static RunQueue run_queue;
static SchedulerStats stats;

/*
 * Never reset, unlike the statistics. What a top half writes is read afresh
 * each time: the tick may change it between any two of the kernel's reads.
 */
static volatile uint32_t ticks;

/*
 * A tick found a program running: its quantum, one tick (ADR-061), is over,
 * and it gives the CPU up the next time it is about to return to ring 3.
 */
static volatile bool reschedule;

/*
 * The earliest deadline of any timed wait, and whether a tick has found it
 * come. The tick only says so; the waits are ended on the way back to ring 3,
 * where a thread gives the CPU up, or by the idle controller (ADR-351).
 */
static Deadlines deadlines;
static volatile bool expiry_pending;

/*
 * Timer interrupts to a tick: 1, but for a stress run, where every interrupt
 * ends a quantum and only every so many move time on (ADR-354).
 */
static uint32_t stress = 1;
static uint32_t interrupts_since_tick;
/* scheduler_milliseconds' last answer, which no later one goes below. */
static uint32_t last_milliseconds;
static uint64_t last_counts;

/*
 * The timestamp counter, where the CPU has one (ADR-416): taken at each timer
 * interrupt, it tells how far into its period a reading is with no port
 * access, where the PIT takes several, each one an exit to a virtual
 * machine's monitor. Its rate is measured against the interrupts themselves,
 * a window of periods at a time, so a reading stays on the ticks; until the
 * first window is measured, and on a CPU without the counter, the PIT is read
 * as before. The first window is short, so that a program's first second
 * reads the PIT little.
 */
#define TSC_FIRST_WINDOW_SHIFT 4U
#define TSC_WINDOW_SHIFT 7U
/* Fewer of the counter's steps to a period than this tell too little of it. */
#define TSC_PERIOD_MIN 1024U
/* A period's steps scaled below this, times a divisor, still fit 32 bits. */
#define TSC_SCALED_LIMIT (1U << 18)

static bool tsc_present;
static uint64_t tsc_at_period;
static bool tsc_window_open;
static uint64_t tsc_window_start;
static uint32_t tsc_window_periods;
static uint32_t tsc_window_shift = TSC_FIRST_WINDOW_SHIFT;
/* The counter's steps to a timer period, 0 while not measured; scaled down by tsc_scale. */
static uint32_t tsc_per_period;
static uint32_t tsc_scale;

/* Where the controller waits while threads run, and resumes once none can. */
static KernelContext runner_context;

/*
 * The one lock every thread holds while it runs the kernel's code (ADR-350).
 * The controller never holds it: it runs only when no thread can, and then
 * nobody does.
 */
static KernelLock kernel_lock;

/* A thread is on the CPU, rather than the controller. */
static bool thread_running;

/*
 * The controller is in cpu_idle: every thread left is blocked, and one of
 * them waits for a deadline only the timer can bring (ADR-062).
 */
static bool idling;

static void record(const Thread *next, scheduler_switch_cause_t cause)
{
    stats.trace[stats.switches % SCHEDULER_TRACE_LEN] = next->tid;
    stats.causes[stats.switches % SCHEDULER_TRACE_LEN] = (uint8_t) cause;
    stats.switches++;

    switch (cause) {
    case SchedulerSwitchStart:
        stats.starts++;
        break;
    case SchedulerSwitchYield:
        stats.yields++;
        break;
    case SchedulerSwitchPreemption:
        stats.preemptions++;
        break;
    case SchedulerSwitchKernelPreemption:
        stats.kernel_preemptions++;
        break;
    case SchedulerSwitchLockWait:
        stats.lock_waits++;
        break;
    case SchedulerSwitchLeave:
        stats.leaves++;
        break;
    }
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

    if (next->state == ThreadAwaitingKernel) {
        panic("a thread waiting for the kernel lock was switched to");
    }

    if (next->context.esp < next->kernel_stack.base ||
        next->context.esp >= next->kernel_stack.top) {
        panic("a thread was resumed with a context outside its kernel stack");
    }
}

/*
 * Eager, on every switch between threads (i386-cpu-contract section 6.2): the
 * thread giving the CPU up keeps its x87 and SSE state, and the next one gets
 * its own back or, the first time it runs, initialized registers, never those
 * of whoever ran before it. A thread that has ended has nothing to keep.
 */
static void keep_fpu(Thread *prev)
{
    if (prev->state == ThreadTerminated) {
        return;
    }

    fpu_keep(prev->fpu);
    prev->fpu_valid = true;
}

static void load_fpu(const Thread *next)
{
    if (next->fpu_valid) {
        fpu_give_back(next->fpu);
    } else {
        fpu_start(next->fpu_control);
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
static void switch_to(Thread *prev, KernelContext *from, Thread *next,
                      scheduler_switch_cause_t cause)
{
    if ((cpu_read_eflags() & CPU_EFLAGS_INTERRUPT) != 0) {
        panic("a thread switch was made with interrupts on");
    }

    if (prev == NULL && kernel_lock_owner(&kernel_lock) != NULL) {
        panic("the controller ran while a thread held the kernel lock");
    }

    check_resumable(next);
    record(next, cause);

    if (prev != NULL) {
        keep_fpu(prev);
    }

    /*
     * A thread switched away inside the kernel gets back exactly the space it
     * had. One switched away from there may have changed a page and not yet
     * flushed it, so whoever runs next starts with an empty TLB (ADR-352).
     */
    bool flush = prev != NULL && prev->kernel_preempted;

    if (next->kernel_preempted) {
        next->kernel_preempted = false;
        if (execution_context_restore(next->preempted_space, next->preempted_loaded)) {
            stats.space_loads++;
        } else {
            stats.space_flushes++;
        }
    } else if (next->process != execution_context_loaded()) {
        execution_context_load_space(next->process);
        stats.space_loads++;
    } else if (flush) {
        VmSpace *space;
        Win32Process *loaded;

        execution_context_save(&space, &loaded);
        execution_context_restore(space, loaded);
        stats.space_flushes++;
    }

    /* Whatever the last tick meant for the thread before, this one starts afresh. */
    reschedule = false;

    next->state = ThreadRunning;
    thread_make_current(next);
    gdt_clear_thread_selector();
    load_fpu(next);
    thread_running = true;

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

void scheduler_hold_new(const Thread *thread)
{
    uint32_t flags = cpu_interrupts_save();

    if (thread->state == ThreadNew) {
        run_queue_remove(&run_queue, thread);
    }

    cpu_interrupts_restore(flags);
}

static bool (*source_waiting)(void);
static void (*source_route)(void);

void scheduler_set_input_source(bool (*waiting)(void), void (*route)(void))
{
    source_waiting = waiting;
    source_route = route;
}

/* The next thread to run: what the run queue holds, and nothing else changed. */
static Thread *pick_next(void)
{
    if (cpu_interrupts_enabled()) {
        panic("the run queue was taken from with interrupts on");
    }

    return run_queue_pop(&run_queue);
}

static void serve_deadlines(void);

/*
 * What was left for a point where no change is half made: the waits whose
 * deadline a tick found come, the readers of the kernel log, which the
 * serial line never wakes itself, since it also writes from inside the
 * scheduler (ADR-174, ADR-351), and the components' interrupts that fired
 * (ADR-380).
 */
void scheduler_serve_pending(void)
{
    uint32_t flags = cpu_interrupts_save();

    serve_deadlines();
    init_services_wake_readers();
    component_irqs_serve();
    component_timeouts_serve();
#ifdef CONFIG_GUI
    user32_exclusive_scan_out();
    display_serve_pending();
#endif

    cpu_interrupts_restore(flags);
}

/*
 * The one place the controller runs with interrupts on but its sections:
 * between two switches, on its own stack, with no work half done. A tick here
 * only moves time on, and says when a wait's deadline has come, which the
 * loop then ends; it never switches, since no thread is running. Input that
 * arrived while idle is routed here, once interrupts are off again.
 */
static void run_until_none_can(bool (*done)(const void *context), const void *context)
{
    for (;;) {
        Thread *next = pick_next();

        /* Nothing to run until what was left for now is done. */
        if (next == NULL) {
            scheduler_serve_pending();
            next = pick_next();
        }

        if (next != NULL) {
            switch_to(NULL, &runner_context, next, SchedulerSwitchStart);
            process_collect();
            continue;
        }

        if (done != NULL && done(context)) {
            return;
        }

        bool input = source_waiting != NULL && source_waiting();

        /*
         * A component's device that interrupted lately may interrupt again
         * (ADR-385), and whoever waits for the network waits for others, as
         * one that waits for input does (ADR-702).
         */
        if (!input && !thread_any_deadline() && !component_irqs_recent() &&
            !thread_any_waits_for_network()) {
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
    switch_to(NULL, &runner_context, thread, SchedulerSwitchStart);
    run_until_none_can(NULL, NULL);
}

void scheduler_run(void)
{
    Thread *next = run_queue_pop(&run_queue);

    if (next != NULL) {
        scheduler_enter(next);
    }
}

void scheduler_run_until(bool (*done)(const void *context), const void *context)
{
    run_until_none_can(done, context);
}

/*
 * Only a thread that entered the kernel from ring 3, on the stack its state
 * says it enters on, can be switched away from here: that is what keeps a
 * switch from ever landing in the middle of the kernel's own work, whether the
 * thread asked for it or the timer did.
 */
static void rotate(const TrapFrame *frame, scheduler_switch_cause_t cause)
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

    switch_to(current, &current->context, next, cause);
}

void scheduler_preempt_kernel(void)
{
    if (cpu_interrupts_enabled()) {
        panic("a thread was preempted in the kernel with interrupts on");
    }

    Thread *current = thread_current();

    if (!scheduler_lock_owned()) {
        panic("a thread was preempted in the kernel without the kernel lock");
    }
    /*
     * A thread changes its own state only in the step that switches it away:
     * one that has just ended, blocked or parked would be queued again here.
     */
    if (current->state != ThreadRunning) {
        panic("a thread was preempted in the kernel while not running");
    }
    if (current->no_switch_depth != 0) {
        return;
    }

    Thread *next = pick_next();

    if (next == NULL) {
        return;
    }

    current->state = ThreadReady;
    current->kernel_preempted = true;
    execution_context_save(&current->preempted_space, &current->preempted_loaded);
    scheduler_add(current);

    switch_to(current, &current->context, next, SchedulerSwitchKernelPreemption);
}

void scheduler_kernel_interrupted(void)
{
    if (thread_running && reschedule) {
        scheduler_preempt_kernel();
    }
}

/* The controller is never switched away, and needs no section. */
void scheduler_no_switch_enter(void)
{
    if (thread_running) {
        thread_current()->no_switch_depth++;
    }
}

void scheduler_no_switch_leave(void)
{
    if (!thread_running) {
        return;
    }

    uint32_t flags = cpu_interrupts_save();
    Thread *current = thread_current();

    if (current->no_switch_depth == 0) {
        panic("a section no switch may cut was ended that was never begun");
    }
    if (--current->no_switch_depth == 0 && reschedule) {
        scheduler_preempt_kernel();
    }

    cpu_interrupts_restore(flags);
}

void scheduler_yield(const TrapFrame *frame)
{
    uint32_t flags = cpu_interrupts_save();

    scheduler_serve_pending();
    scheduler_lock_leave();
    rotate(frame, SchedulerSwitchYield);
    scheduler_lock_enter();

    cpu_interrupts_restore(flags);
}

void scheduler_preempt(const TrapFrame *frame)
{
    if (!reschedule) {
        return;
    }

    reschedule = false;
    rotate(frame, SchedulerSwitchPreemption);
}

static void leave(void);

/*
 * The waits already due are ended first, while the thread is still running,
 * so it can never end its own; its own deadline then joins the others. The
 * log's readers are left for the next thread's way back to ring 3: this one
 * may be a reader, queued for the log a moment ago.
 */
void scheduler_block(void)
{
    uint32_t flags = cpu_interrupts_save();
    Thread *current = thread_current();

    serve_deadlines();

    current->state = ThreadBlocked;
    stats.blocks++;
    if (current->wait.has_deadline) {
        deadlines_note(&deadlines, current->wait.deadline);
    }

    scheduler_lock_leave();
    leave();
    scheduler_lock_enter();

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

static void leave(void)
{
    Thread *current = thread_current();
    Thread *next = pick_next();

    if (next != NULL) {
        switch_to(current, &current->context, next, SchedulerSwitchLeave);
        return;
    }

    if (kernel_lock_owner(&kernel_lock) != NULL) {
        panic("the last thread left the CPU with the kernel lock held");
    }

    keep_fpu(current);
    thread_running = false;
    context_switch(&current->context, &runner_context);
}

void scheduler_leave(void)
{
    uint32_t flags = cpu_interrupts_save();

    scheduler_serve_pending();
    scheduler_lock_leave();
    leave();
    scheduler_lock_enter();

    cpu_interrupts_restore(flags);
}

bool scheduler_lock_held(void)
{
    return !thread_running || scheduler_lock_owned();
}

bool scheduler_lock_owned(void)
{
    return thread_running && kernel_lock_owner(&kernel_lock) == thread_current();
}

/*
 * A thread that finds the lock held waits behind whoever waits already, and
 * lends the CPU to the holder meanwhile: the holder was switched away inside
 * the kernel, or was handed the lock and has not run yet, and is ready either
 * way. The waiter comes back once it is handed the lock (ADR-350).
 */
void scheduler_lock_enter(void)
{
    uint32_t flags = cpu_interrupts_save();
    Thread *current = thread_current();

    if (!thread_running || current == NULL) {
        panic("the kernel lock was asked for outside a thread");
    }

    if (!kernel_lock_take(&kernel_lock, current)) {
        Thread *owner = kernel_lock_owner(&kernel_lock);

        if (owner == current) {
            panic("the kernel lock was taken twice");
        }
        if (owner->state != ThreadReady || !kernel_lock_wait(&kernel_lock, current)) {
            panic("the kernel lock is held by a thread that cannot run");
        }

        current->state = ThreadAwaitingKernel;
        scheduler_remove(owner);
        switch_to(current, &current->context, owner, SchedulerSwitchLockWait);

        if (kernel_lock_owner(&kernel_lock) != current) {
            panic("a thread came back from waiting for the kernel lock without it");
        }
    }

    cpu_interrupts_restore(flags);
}

bool scheduler_lock_try(void)
{
    uint32_t flags = cpu_interrupts_save();
    bool taken = thread_running && kernel_lock_take(&kernel_lock, thread_current());

    cpu_interrupts_restore(flags);

    return taken;
}

void scheduler_lock_leave(void)
{
    uint32_t flags = cpu_interrupts_save();

    if (!scheduler_lock_owned()) {
        panic("the kernel lock was given up by a thread that did not hold it");
    }
    if (thread_current()->no_switch_depth != 0) {
        panic("the kernel lock was given up inside a section no switch may cut");
    }

    /*
     * The thread that has waited longest gets it and runs next, ahead of any
     * thread queued before; the one giving it up gives way at its next chance.
     * Nobody waits more than one round of hand-offs.
     */
    Thread *next = kernel_lock_give(&kernel_lock);

    if (next != NULL) {
        if (next->state != ThreadAwaitingKernel) {
            panic("the kernel lock was handed to a thread not waiting for it");
        }
        next->state = ThreadReady;
        if (!run_queue_push_front(&run_queue, next)) {
            panic("a thread handed the kernel lock could not be queued");
        }
        reschedule = true;
        stats.lock_handoffs++;
    }

    cpu_interrupts_restore(flags);
}

void scheduler_lock_drop(Thread *thread)
{
    uint32_t flags = cpu_interrupts_save();

    if (kernel_lock_owner(&kernel_lock) == thread && thread_running) {
        panic("a thread holding the kernel lock was stopped");
    }
    kernel_lock_drop(&kernel_lock, thread);

    cpu_interrupts_restore(flags);
}

static void serve_deadlines(void)
{
    uint32_t flags = cpu_interrupts_save();

    if (expiry_pending) {
        expiry_pending = false;
        deadlines_clear(&deadlines);
        thread_expire_deadlines(ticks, &deadlines);
    }

    cpu_interrupts_restore(flags);
}

/* A window's last period ended: the counter's rate, and the next window from here. */
static void tsc_window_measured(uint64_t now)
{
    uint64_t steps = (now - tsc_window_start) >> tsc_window_shift;
    uint32_t per_period = steps >= TSC_PERIOD_MIN && steps <= UINT32_MAX ? (uint32_t) steps : 0U;
    uint32_t scale = 0;

    while ((per_period >> scale) >= TSC_SCALED_LIMIT) {
        scale++;
    }
    tsc_per_period = per_period;
    tsc_scale = scale;
    tsc_window_start = now;
    tsc_window_periods = 0;
    tsc_window_shift = TSC_WINDOW_SHIFT;
}

/* A timer interrupt: its period began now, by the counter. */
static void tsc_period_began(uint64_t now)
{
    tsc_at_period = now;
    if (!tsc_window_open) {
        tsc_window_open = true;
        tsc_window_start = now;
        tsc_window_periods = 0;
        return;
    }
    if (++tsc_window_periods == (1U << tsc_window_shift)) {
        tsc_window_measured(now);
    }
}

/*
 * What channel 0 has counted since its period began, by the counter, with
 * interrupts off: no port is read. Past the period's end, its interrupt not
 * taken yet, the reading stands at the end. False while no rate is measured.
 */
static bool tsc_elapsed(uint32_t divisor, uint32_t *elapsed)
{
    uint32_t per_period = tsc_per_period;

    if (per_period == 0) {
        return false;
    }

    uint64_t since = cpu_tsc_read() - tsc_at_period;
    uint32_t counted = divisor - 1U;

    if (since < per_period) {
        uint32_t share = ((uint32_t) since >> tsc_scale) * divisor / (per_period >> tsc_scale);

        counted = share < counted ? share : counted;
    }
    *elapsed = counted;

    return true;
}

/*
 * The interrupts since the last tick and what channel 0 has counted into
 * the current one, with interrupts off: by the timestamp counter where one is
 * measured, else from the PIT, where a reload whose interrupt is still
 * requested counts already (scheduler_milliseconds).
 */
static uint32_t into_tick(uint32_t *periods, uint32_t *divisor)
{
    uint32_t elapsed;

    *periods = interrupts_since_tick;
    *divisor = pit_divisor();
    if (tsc_elapsed(*divisor, &elapsed)) {
        return elapsed;
    }
    elapsed = pit_elapsed(divisor);
    if (pic_master_requested(PIT_IRQ_LINE) && elapsed < *divisor / 2) {
        (*periods)++;
    }

    return elapsed;
}

void scheduler_time_init(void)
{
    tsc_present = cpu_tsc_reported();
}

bool scheduler_tsc_measured(void)
{
    return tsc_per_period != 0;
}

bool scheduler_tsc_into_period(uint32_t *counts)
{
    return tsc_elapsed(pit_divisor(), counts);
}

void scheduler_tick(uint32_t line, void *context, const TrapFrame *frame)
{
    (void) line;
    (void) context;

    if (tsc_present) {
        tsc_period_began(cpu_tsc_read());
    }
    stats.ticks++;
    if (++interrupts_since_tick >= stress) {
        interrupts_since_tick = 0;
        ticks++;
    }

    /*
     * The waits themselves are left alone: whatever the tick interrupted may
     * be in the middle of changing them. They are ended where nothing is
     * (ADR-351), and a deadline is a bound, so a wait ended later is ended
     * in time.
     */
    if (deadlines_due(&deadlines, ticks)) {
        expiry_pending = true;
    }
    component_timeouts_tick(ticks);

    /*
     * A thread's quantum ends at a tick whether it was in its program or in
     * the kernel (ADR-079); the kernel may switch it there, holding the lock
     * (ADR-352). The controller is idle, or in a section of long work.
     */
    if (trap_frame_from_user(frame)) {
        reschedule = true;
        return;
    }

    if (thread_running) {
        if (!scheduler_lock_owned()) {
            panic("a tick was taken in the kernel outside the kernel lock");
        }
        stats.kernel_ticks++;
        reschedule = true;
        return;
    }

    if (idling) {
        stats.idle_ticks++;
    } else {
        stats.window_ticks++;
    }
}

/*
 * Milliseconds since the machine started, to the millisecond (ADR-389): the
 * ticks, the interrupts since the last one, and what channel 0 has counted
 * since its last reload, all read with interrupts off; that count by the
 * timestamp counter where the CPU has one (ADR-416). A reload whose
 * interrupt is still requested counts already: the latched count then shows
 * the new period's start, less than half of it gone. QEMU's count can show
 * the reload before its timer requests the interrupt, so the answer is never
 * less than the last one: at worst it stands for part of a tick.
 */
uint32_t scheduler_milliseconds(void)
{
    uint32_t flags = cpu_interrupts_save();
    uint32_t divisor;
    uint32_t periods;
    uint32_t elapsed = into_tick(&periods, &divisor);
    uint32_t whole = ticks;

    cpu_interrupts_restore(flags);

    /* Microseconds into the tick: each interrupt's period is the tick's share. */
    uint32_t period_us = 1000000U / PIT_TICK_HZ / stress;
    uint32_t into_tick_us = periods * period_us + elapsed * period_us / divisor;

    uint32_t now = whole * (1000U / PIT_TICK_HZ) + into_tick_us / 1000U;

    if ((int32_t) (now - last_milliseconds) < 0) {
        now = last_milliseconds;
    }
    last_milliseconds = now;

    return now;
}

/*
 * The same reading as scheduler_milliseconds, kept in the PIT's own counts:
 * each tick its interrupts' whole periods, then what channel 0 has counted
 * since its last reload. A stress run's faster interrupts leave the rate as
 * it is, and the answer is never less than the last one, for the reason
 * scheduler_milliseconds gives. The multiplies are 32 by 32 bits, which need
 * no helper.
 */
uint64_t scheduler_counts(void)
{
    uint32_t flags = cpu_interrupts_save();
    uint32_t divisor;
    uint32_t periods;
    uint32_t elapsed = into_tick(&periods, &divisor);
    uint64_t now = (uint64_t) ticks * (divisor * stress) + periods * divisor + elapsed;

    if (now < last_counts) {
        now = last_counts;
    }
    last_counts = now;
    cpu_interrupts_restore(flags);

    return now;
}

uint32_t scheduler_ticks(void)
{
    return ticks;
}

void scheduler_set_stress(uint32_t factor)
{
    uint32_t flags = cpu_interrupts_save();

    stress = factor == 0 || factor > PIT_STRESS_MAX ? 1U : factor;
    interrupts_since_tick = 0;
    pit_set_rate(stress);
    /* The period changed: the counter's rate is measured again. */
    tsc_per_period = 0;
    tsc_window_open = false;
    tsc_window_shift = TSC_FIRST_WINDOW_SHIFT;

    cpu_interrupts_restore(flags);
}

uint32_t scheduler_stress(void)
{
    return stress;
}

const SchedulerStats *scheduler_stats(void)
{
    return &stats;
}

void scheduler_reset_stats(void)
{
    memset(&stats, 0, sizeof(stats));
}
