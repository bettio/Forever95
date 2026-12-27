/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _SCHEDULER_H_
#define _SCHEDULER_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "thread_pool.h"
#include "trap_frame.h"

/*
 * Round robin over every thread of every process (protected-runtime spec
 * section 11, ADR-060, ADR-061). A thread gives the CPU up by asking to, by
 * ending, or when the timer says its quantum is over: on its way back to
 * ring 3, or inside the kernel's code, where it keeps the kernel lock
 * (ADR-350, ADR-352). Every switch happens with interrupts off.
 */

/* How many of the most recent switches the trace keeps. */
#define SCHEDULER_TRACE_LEN 256U

/* Why the scheduler switched threads: every switch has one cause (ADR-354). */
typedef enum
{
    /* The controller starting the first thread queued. */
    SchedulerSwitchStart,
    /* A yield, from inside the gate, out of ring 3. */
    SchedulerSwitchYield,
    /* The end of a quantum, out of ring 3. */
    SchedulerSwitchPreemption,
    /* The end of a quantum inside the kernel, the kernel lock kept (ADR-352). */
    SchedulerSwitchKernelPreemption,
    /* A thread that found the kernel lock held, to the thread holding it (ADR-350). */
    SchedulerSwitchLockWait,
    /* A thread that blocked, parked or ended. */
    SchedulerSwitchLeave
} scheduler_switch_cause_t;

typedef struct
{
    /*
     * Switches from one thread to another, the controller's included. Each
     * has one cause, counted below, so the causes add up to it.
     */
    uint32_t switches;

    /* The switches the controller made, to the first thread queued. */
    uint32_t starts;

    /* The switches that made a yield: from inside the gate, out of ring 3. */
    uint32_t yields;

    /* The switches the timer made: out of ring 3, at the end of a quantum. */
    uint32_t preemptions;

    /* The switches away from a thread that blocked, parked or ended. */
    uint32_t leaves;

    /* The switches away from a thread inside the kernel, holding the kernel lock (ADR-352). */
    uint32_t kernel_preemptions;

    /*
     * The switches away from a thread that found the kernel lock held, to the
     * thread holding it; and how many times the lock was handed on to a
     * thread waiting for it (ADR-350). A wait for the lock is not a block.
     */
    uint32_t lock_waits;
    uint32_t lock_handoffs;

    /* Threads that blocked, and blocked threads made runnable again. */
    uint32_t blocks;
    uint32_t wakes;

    /* How many switches had to load another process's directory. */
    uint32_t space_loads;

    /*
     * How many reloaded the one loaded, to empty the TLB after a thread
     * switched away inside the kernel, maybe between changing a page and
     * flushing it (ADR-352).
     */
    uint32_t space_flushes;

    /*
     * Timer interrupts, a tick each but in a stress run (ADR-354); how many
     * found the kernel at work in ring 0 outside an interruptible section,
     * which is never meant to happen; how many found it idle, waiting for a
     * deadline with nothing to run; and how many found it inside a section of
     * long work (ADR-079).
     */
    uint32_t ticks;
    uint32_t kernel_ticks;
    uint32_t idle_ticks;
    uint32_t window_ticks;
    /* Waits a tick ended because their deadline had passed. */
    uint32_t timeouts;

    /* The TID each switch went to, oldest first once it has wrapped. */
    uint32_t trace[SCHEDULER_TRACE_LEN];

    /* Why each of those switches was made, a scheduler_switch_cause_t. */
    uint8_t causes[SCHEDULER_TRACE_LEN];
} SchedulerStats;

/**
 * @brief Queue a new, parked or yielding thread behind every other
 *
 * A thread that is queued already is a kernel bug, and panics.
 */
void scheduler_add(Thread *thread);

/**
 * @brief Take a thread out of the queue, if it is there
 */
void scheduler_remove(const Thread *thread);

/**
 * @brief Take a thread that has not run yet out of the queue, and leave any
 *        other where it is
 *
 * A tick may have a new thread run at any moment, whoever holds the kernel
 * lock. One that has run is in the queue again as a ready thread, and nothing
 * would put it back, so what it is and its removal are one step.
 */
void scheduler_hold_new(const Thread *thread);

/**
 * @brief Run the queue until nothing is left in it
 *
 * For the controller. Returns once a thread has stopped with no other
 * waiting for the CPU.
 */
void scheduler_run(void);

/**
 * @brief Run the queue until nothing in it can run and what the round is for is done
 *
 * For the controller, while a boot waits for one thing. scheduler_run() goes
 * on for as long as anything may still come, and a component's device that
 * interrupted within the last second says that something may (ADR-385): on a
 * network where others talk all the time, for ever. If nothing can run and
 * nothing may come, this returns too, with @p done still false; with NULL
 * for @p done, only then.
 */
void scheduler_run_until(bool (*done)(const void *context), const void *context);

/**
 * @brief Keep a run going while threads wait for input
 *
 * With a source set, a run does not end while @p waiting says a thread waits
 * for something input could bring: the kernel idles, and after each
 * interrupt @p route takes what arrived, at that safe point, and wakes whom
 * it concerns. Only the runtime kernel sets one. A test's run still ends
 * once every thread waits, so the test can act (ADR-083).
 */
void scheduler_set_input_source(bool (*waiting)(void), void (*route)(void));

/**
 * @brief Run one thread, from the controller, until it stops with nothing queued
 */
void scheduler_enter(Thread *thread);

/**
 * @brief Let the next queued thread run, from inside the gate
 *
 * The running thread goes to the back of the queue and returns from here the
 * next time its turn comes. With nothing queued it returns at once.
 *
 * @param frame The gate entry the thread asked from
 */
void scheduler_yield(const TrapFrame *frame);

/**
 * @brief Let the next queued thread run if the running one's quantum is over
 *
 * Called with every frame about to return to ring 3, one of the two points a
 * thread is preempted at; the other is inside the kernel, when an interrupt
 * finds the quantum over there (ADR-352). Before the quantum is over, or with
 * nothing queued, it returns at once.
 *
 * @param frame The entry the thread is about to return from
 */
void scheduler_preempt(const TrapFrame *frame);

/**
 * @brief Let the next queued thread run, from inside the kernel, keeping the
 *        kernel lock
 *
 * What an interrupt does to a thread in the kernel's code once its quantum is
 * over (ADR-352), and what the kernel probe asks for by hand. The thread goes
 * behind the others and comes back here, with the space it had loaded. With
 * nothing queued, or inside a section no switch may cut, it returns at once.
 * Interrupts off.
 */
void scheduler_preempt_kernel(void);

/**
 * @brief What an interrupt that found a thread in the kernel's code does last
 *
 * Once the thread's quantum is over, it is switched away there and then,
 * keeping the kernel lock (ADR-352). The controller, idle or in a section of
 * long work, is never switched away. Interrupts off.
 */
void scheduler_kernel_interrupted(void);

/**
 * @brief Begin kernel code no switch may cut
 *
 * Interrupts stay on and their top halves run; a switch that comes due
 * meanwhile is made when the section ends. For a loop that must be one step
 * against the program's other threads and is too long to run with
 * interrupts off (ADR-353). It may not block.
 */
void scheduler_no_switch_enter(void);

/**
 * @brief End a section scheduler_no_switch_enter() began
 */
void scheduler_no_switch_leave(void);

/**
 * @brief Stop the running thread until something wakes it, from inside the gate
 *
 * The thread is ThreadBlocked and out of the queue, so nothing runs it until
 * scheduler_wake; it returns from here when it runs again. The next queued
 * thread runs meanwhile, or with none the controller does, and finds the
 * thread's process neither ended nor parked: nothing is left that could wake
 * it.
 */
void scheduler_block(void);

/**
 * @brief Queue a blocked thread again
 *
 * @param thread A ThreadBlocked thread
 * @param result What its wait comes to, left in its wait record
 */
void scheduler_wake(Thread *thread, uint32_t result);

/**
 * @brief Queue a blocked thread again because its wait's deadline has passed
 *
 * @param thread A ThreadBlocked thread whose wait has a deadline
 */
void scheduler_time_out(Thread *thread);

/**
 * @brief Give the CPU up for good or until resumed, from a thread that has stopped
 *
 * The caller has already marked the thread terminated or parked. The next
 * queued thread runs, or with none the controller does. A parked thread
 * returns from here when it is run again.
 */
void scheduler_leave(void);

/*
 * The kernel lock (ADR-350). A thread holds it whenever it runs the kernel's
 * code: it is taken at every entry from ring 3 or virtual-8086 mode, and
 * given up on the way back, where the thread blocks, yields, parks or ends,
 * and before a call into the program. The controller never holds it, and
 * runs only when no thread does.
 */

/**
 * @brief Take the kernel lock for the running thread
 */
void scheduler_lock_enter(void);

/**
 * @brief Take the kernel lock for the running thread if nobody holds it
 *
 * @return Whether it was taken
 */
bool scheduler_lock_try(void);

/**
 * @brief Give up the kernel lock the running thread holds
 */
void scheduler_lock_leave(void);

/**
 * @brief Whether what runs may change the kernel's state: a thread holding
 *        the kernel lock, or the controller
 */
bool scheduler_lock_held(void);

/**
 * @brief Whether the running thread holds the kernel lock
 */
bool scheduler_lock_owned(void);

/**
 * @brief Take a thread that is being stopped out of the kernel lock's queue
 *
 * It is never handed the lock then. A thread holding it cannot be stopped:
 * whoever stops it needs the lock.
 */
void scheduler_lock_drop(Thread *thread);

/**
 * @brief Do what was left for a point where no change is half made
 *
 * The timed waits whose deadline a tick found come are ended: the timer's
 * top half only notes that one has (ADR-351). The readers of the kernel log
 * with more to read are woken (ADR-174). Called on every way back to ring 3,
 * where a thread gives the CPU up, and by the idle controller; cheap when
 * nothing is left.
 */
void scheduler_serve_pending(void);

/**
 * @brief Count a timer tick
 *
 * A tick can interrupt a program, a thread's kernel code, which runs with
 * interrupts on once it holds the kernel lock, the idle loop or one of the
 * controller's interruptible sections; each is counted apart (ADR-351). It
 * ends a running thread's quantum wherever it runs, and says when a timed
 * wait's deadline has come, but ends no wait itself.
 *
 * It is the timer line's top half (irq_handler_t).
 *
 * @param line The timer's IRQ line
 * @param context Unused
 * @param frame The interrupted state
 */
void scheduler_tick(uint32_t line, void *context, const TrapFrame *frame);

/**
 * @brief Ticks since boot
 */
uint32_t scheduler_ticks(void);

/** @brief Milliseconds since the machine started, to the millisecond (ADR-389). */
uint32_t scheduler_milliseconds(void);

/** @brief The PIT's input clock counted since the machine started, for QueryPerformanceCounter */
uint64_t scheduler_counts(void);

/**
 * @brief Find whether the CPU has a timestamp counter to read time by
 *
 * Once at boot, before the timer's line is opened (ADR-416).
 */
void scheduler_time_init(void);

/** @brief Whether the timestamp counter's rate is measured, so time reads take no port */
bool scheduler_tsc_measured(void);

/**
 * @brief What channel 0 has counted into the current period, by the timestamp counter
 *
 * For a test (ADR-416), with interrupts off, beside the PIT's own count.
 *
 * @param counts where the count goes
 * @return false while no rate is measured
 */
bool scheduler_tsc_into_period(uint32_t *counts);

/**
 * @brief Make every quantum shorter than a tick, for a stress run
 *
 * The timer interrupts @p factor times a tick, and each interrupt that finds
 * a thread running ends its quantum; time still moves a tick at a time
 * (ADR-354).
 *
 * @param factor Interrupts to a tick: 1 for none, at most PIT_STRESS_MAX
 */
void scheduler_set_stress(uint32_t factor);

/**
 * @brief The factor scheduler_set_stress() last set
 */
uint32_t scheduler_stress(void);

/**
 * @brief What the scheduler has done since the last reset
 */
const SchedulerStats *scheduler_stats(void);

/**
 * @brief Start counting afresh
 */
void scheduler_reset_stats(void);

#ifdef __cplusplus
}
#endif

#endif /* _SCHEDULER_H_ */
