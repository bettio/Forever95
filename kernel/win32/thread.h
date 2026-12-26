/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _THREAD_H_
#define _THREAD_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdint.h>

#include "address_space.h"
#include "deadlines.h"
#include "thread_pool.h"

/*
 * The layout is fixed by kernel-abi.md section 11 and matches the start of a
 * real Win32 thread information block, which is what makes it safe for code
 * that reads it by offset rather than through any declaration of ours
 * (ADR-013). A shorter arrangement was proposed elsewhere and loses to this
 * one for exactly that reason.
 */
typedef struct
{
    uint32_t exception_list;
    uint32_t stack_high;
    uint32_t stack_low;
    uint32_t last_error;
} Win32ThreadBlock;

_Static_assert(offsetof(Win32ThreadBlock, exception_list) == 0, "FS:[0] is the SEH chain head");
_Static_assert(offsetof(Win32ThreadBlock, stack_high) == 4, "FS:[4] is the stack base");
_Static_assert(offsetof(Win32ThreadBlock, stack_low) == 8, "FS:[8] is the stack limit");
_Static_assert(offsetof(Win32ThreadBlock, last_error) == 12, "FS:[12] is the last error");

/*
 * The least a thread's stack reserves, whatever its program's header asks
 * for; most ask for 1 MiB. Its pages are given from the top down as they are
 * reached (thread_stack_reach), so what is never used costs addresses and no
 * memory.
 */
#define THREAD_STACK_SIZE (256U * 1024U)

/* The most a header or a program may have, well inside the private arena. */
#define THREAD_STACK_SIZE_MAX 0x10000000U

/*
 * What a thread has of its stack as it starts, beside the page to be touched
 * next. Windows 95 commits as much as the header or CreateThread names, one
 * page mostly (Q125STK); more than that is given here as it is reached.
 */
#define THREAD_STACK_FIRST VM_PAGE_SIZE

/*
 * Reserved on both sides of a stack and never given, as on Windows 95
 * (Q125STK): running past either end is a fault, and no write into whatever
 * lies there.
 */
#define THREAD_STACK_MARGIN 0x10000U

/*
 * The last two pages are given together when the stack first reaches the
 * upper one, and the thread hears then that its stack ends, with what is left
 * of them for its handler (Q125STK).
 */
#define THREAD_STACK_LAST (2U * VM_PAGE_SIZE)

/*
 * The thread blocks of a process, one page each, at the very top of its
 * private arena (ADR-056). Kept out of the way of lowest-fit placement, so
 * where a program's DLLs, stack and allocations land does not depend on how
 * many threads it has.
 */
#define THREAD_TIB_AREA_BASE 0x7FFE0000U
#define THREAD_TIB_AREA_SIZE (THREADS_PER_PROCESS * VM_PAGE_SIZE)

_Static_assert(THREAD_TIB_AREA_BASE + THREAD_TIB_AREA_SIZE == VM_SHARED_BASE,
               "the thread blocks end the private arena");
_Static_assert(THREAD_TIB_AREA_SIZE % REGIONS_GRANULARITY == 0,
               "the thread block area is one whole reservation");

typedef enum
{
    ThreadOk,
    ThreadNoSlot,
    ThreadNoMemory
} thread_error_t;

typedef enum
{
    /* No page to give there: the access is what it looks like. */
    ThreadStackElsewhere,
    ThreadStackGiven,
    /* Given, and they are the stack's last. */
    ThreadStackEnds
} thread_stack_reach_t;

/**
 * @brief Create a thread of a process, with everything it owns
 *
 * Takes a pool slot, maps the slot's kernel stack, reserves a user stack and
 * gives its first pages, and commits the first free thread block page, which
 * is filled in through its own address: the process's space must be the loaded
 * one. The first thread of a process is its primary one; any other is created
 * the same way and owns the same things.
 *
 * The stack takes the lowest free slot in the private arena, so the primary
 * thread is created after the program and its DLLs are placed, which leaves
 * their preferred bases and the slots just above the program to them
 * (ADR-054).
 *
 * @param process The owning process
 * @param space Its private arena
 * @param stack_size Bytes of user stack, a whole number of REGIONS_GRANULARITY
 * @param[out] thread_out Receives the thread, ThreadNew
 * @return ThreadOk, or why nothing was created
 */
thread_error_t thread_create(Win32Process *process, AddressSpace *space, uint32_t stack_size,
                             Thread **thread_out);

/**
 * @brief Give a thread's stack the pages down to one that has been reached
 *
 * Every page between it and those already there comes with it, and the thread
 * block's stack limit follows. Windows 95 gives the next page alone, below
 * what the header or CreateThread asked to have at the start (Q125STK); as
 * that is not given at once here, any touch inside the stack counts.
 *
 * @param space The process's private arena, which need not be the loaded one
 * @param address What was touched and is not there
 */
thread_stack_reach_t thread_stack_reach(Thread *thread, AddressSpace *space, uint32_t address);

/**
 * @brief The thread of a process whose stack holds an address, or NULL
 */
Thread *thread_of_stack(const Win32Process *process, uint32_t address);

/**
 * @brief Give a thread the whole of its stack, as a component has it, which grows none
 *
 * @return Whether there was memory for it
 */
bool thread_stack_fill(AddressSpace *space, Thread *thread);

/**
 * @brief Give back everything a thread owns, then its slot
 *
 * If it was the current thread there is none afterwards, and FS spans nothing.
 */
void thread_destroy(AddressSpace *space, Thread *thread);

/**
 * @brief Destroy every thread a process has
 */
void thread_destroy_process(Win32Process *process, AddressSpace *space);

/**
 * @brief End every thread of a process but one, wherever each is
 *
 * They leave the run queue and never run again; each keeps its slot,
 * ThreadTerminated, with no exit code, until the process is reaped.
 *
 * @param process The process
 * @param keep The thread that goes on running, if any
 */
void thread_stop_others(const Win32Process *process, const Thread *keep);

/**
 * @brief Have a thread, not the running one, end itself when its turn comes
 *
 * It is taken from wherever it is, a call it was blocked in included, and
 * what it held there is given back now; it runs no more of the program and
 * goes back to nothing in the kernel.
 *
 * @param thread The thread, of any process, which has not ended
 * @param exit_code Its exit code
 * @param end Where it starts, on an empty kernel stack: with interrupts off
 *            and without the kernel lock. It ends the thread.
 */
void thread_condemn(Thread *thread, uint32_t exit_code, void (*end)(void));

/*
 * The flags a thread starts with (protected-runtime spec section 7.5):
 * interrupts on and IOPL 0, so the program can neither turn them off nor
 * reach a port. Every gate is an interrupt gate: the kernel turns them on
 * again only once the thread holds the kernel lock (ADR-351). The direction
 * flag is clear as kernel-abi.md section 10 requires on entry.
 */
#define THREAD_INITIAL_EFLAGS 0x00000202U

/**
 * @brief Give a new thread the trap frame it is first entered through
 *
 * The frame sits at the top of the thread's kernel stack and returns to eip
 * in ring 3 with the flat user selectors, FS on the thread block, and ESP at
 * user_esp. Every general register is zero; the caller sets any it passes
 * something in.
 *
 * @return The frame, for the caller to fill in further
 */
TrapFrame *thread_set_entry(Thread *thread, uint32_t eip, uint32_t user_esp);

/**
 * @brief Give a thread that is not a process's first its first trap frame
 *
 * It starts in the startup code's thread entry, on the top of its own stack,
 * which calls start(argument) as __stdcall and hands what that returns to
 * thread_return.
 *
 * @param thread A new thread
 * @param start The start routine, in the program's space
 * @param argument Its one argument
 */
void thread_set_start(Thread *thread, uint32_t start, uint32_t argument);

/**
 * @brief Call program code from inside the gate, in ring 3, and wait for it
 *
 * For the calls the kernel owes a program in the middle of serving it, such
 * as the DllMain a LoadLibraryA has to run. The kernel's own frames stay where
 * they are; the call leaves through a fresh frame below them, with the TSS
 * pointing just below that, so the program's next entry cannot reach them.
 * The call's return address has to lead to the startup code's callback return,
 * which enters the gate and comes back through thread_return_from_user.
 *
 * @param eip Where to call
 * @param user_esp The program's stack, with the arguments and return address
 *        already on it
 * @param[out] result_out Receives EAX as the program returned it
 * @return false when the thread is already as deep in such calls as it can go
 */
/**
 * @brief Run ring 3 from a frame of the caller's until the code it enters returns or is ended
 *
 * thread_call_user's way in, for any frame: a flat one, or a virtual-8086
 * one with the guest's segments after it (ADR-270), or a protected-mode one of
 * the process's own table (ADR-334). A data segment register of @p frame that
 * the processor would refuse becomes null.
 *
 * @return false when the thread is already as deep in such calls as it can go,
 *         or the frame's code or stack segment cannot be returned to
 */
bool thread_enter_user(TrapFrame *frame, uint32_t frame_size, uint32_t *result_out);

bool thread_call_user(uint32_t eip, uint32_t user_esp, uint32_t *result_out);

/**
 * @brief The ring 0 stack the current thread's next entry from ring 3 lands on
 *
 * The top of its kernel stack, or, inside a call into the program, the stack
 * that call left below the kernel's frames. What the TSS must say.
 *
 * @return The stack, or 0 with no thread running
 */
uint32_t thread_entry_stack(void);

/**
 * @brief Whether the current thread is inside thread_call_user
 */
bool thread_in_user_call(void);

/**
 * @brief Resume the kernel where the innermost call into the program was made
 *
 * The frames of the gate entry this is called from are abandoned.
 *
 * @param result What the program returned
 */
__attribute__((noreturn)) void thread_return_from_user(uint32_t result);

/**
 * @brief Run a new or parked thread until nothing is left to run
 *
 * The caller's context is saved, the thread is made current, and its kernel
 * context is resumed: onto its kernel stack, and out through its trap frame,
 * or back into the gate entry it parked in. Returns once a thread has called
 * thread_exit or thread_park with no other thread queued (ADR-060).
 */
void thread_run(Thread *thread);

/**
 * @brief Stop the running thread where it is and let the next one run
 *
 * Called from inside the gate. The thread keeps its kernel stack and the
 * frames on it, ThreadParked, and the next thread_run of it returns from
 * here, which is back into the gate entry it parked in. The next queued
 * thread runs meanwhile, or with none, whoever ran it.
 */
void thread_park(void);

/**
 * @brief Wait while SuspendThread holds the running thread
 *
 * Called with the kernel lock held, on the thread's way back to the program
 * or into it, which a suspended thread does not go on with until its last
 * ResumeThread wakes it. The lock is given up meanwhile.
 */
void thread_wait_while_suspended(void);

/**
 * @brief End the running thread and let the next one run
 *
 * The thread keeps its slot, ThreadTerminated, until it is destroyed. The
 * next queued thread runs, or with none, whoever ran it.
 */
__attribute__((noreturn)) void thread_exit(void);

/**
 * @brief End the running thread with what its start routine returned
 *
 * ExitThread ends a thread the same way. Every thread blocked waiting for it
 * runs again.
 */
__attribute__((noreturn)) void thread_return(uint32_t exit_code);

/**
 * @brief Whether a process has a thread other than one that has not ended
 *
 * A blocked or parked thread counts: something may still let it run.
 *
 * @param process The process
 * @param thread The thread not to count
 */
bool thread_others_live(const Win32Process *process, const Thread *thread);

/**
 * @brief How many of a process's threads have not ended, blocked and parked ones included
 */
uint32_t thread_count_of(const Win32Process *process);

/**
 * @brief The most any thread's kernel stack held, in bytes, among the threads gone so far
 */
uint32_t thread_kernel_stack_deepest(void);

/* The wait thread_wait_for_end makes when it is given no deadline. */
#define THREAD_NO_DEADLINE 0U

/**
 * @brief Block the running thread, from inside the gate, until a thread ends
 *        or a number of ticks has passed
 *
 * The thread waited for may be the running one itself, which then only ever
 * times out, as a Win32 thread waiting on its own handle does.
 *
 * @param target A thread of the running thread's process that has not ended
 * @param ticks How many ticks to wait at most, or THREAD_NO_DEADLINE
 * @return Whether the thread ended, rather than the time running out
 */
bool thread_wait_for_end(Thread *target, uint32_t ticks);

/**
 * @brief Block the running thread, from inside the gate, until a process ends
 *        or a number of ticks has passed
 *
 * @param ended The process's queue of waiters, which its end wakes
 * @param pid The process, for the wait's record
 * @param ticks How many ticks to wait at most, or THREAD_NO_DEADLINE
 * @return Whether the process ended, rather than the time running out
 */
bool thread_wait_for_process(WaitQueue *ended, uint32_t pid, uint32_t ticks);

/**
 * @brief Block the running thread, from inside the gate, on a machine-wide
 *        object's queue until it is woken or a number of ticks has passed
 *
 * The wait holds a reference to the object, so the object outlives every
 * handle closed while the thread waits. The reference goes back when the
 * thread runs again, or when it is destroyed without having run.
 *
 * @param object The object waited on, a SharedObject
 * @param queue Its queue of waiters
 * @param ticks How many ticks to wait at most, or THREAD_NO_DEADLINE
 * @return Whether the thread was woken, rather than the time running out
 */
bool thread_wait_for_object(void *object, WaitQueue *queue, uint32_t ticks);

/**
 * @brief Block the running thread, from inside the gate, on several queues at
 *        once until one of them gives it up or a number of ticks has passed
 *
 * Block i goes on queues[i]; whichever queue gives the thread up takes it off
 * the others, and wait_queue_taken_by says which (ADR-223). A wait for all
 * is never handed an object by a signal, only woken to look again.
 *
 * @param blocks count blocks, which stay where they are until it returns
 * @param queues The queues, count of them
 * @param count How many, at least 1
 * @param all Whether the wait is for all of the objects
 * @param ticks How many ticks to wait at most, or THREAD_NO_DEADLINE
 * @param many What the wait holds, given back by many_release if the thread is
 *        destroyed before it runs again; the caller gives it back otherwise
 * @param many_release How to give it back
 * @return Whether the thread was woken, rather than the time running out
 */
bool thread_wait_for_many(WaitBlock *blocks, WaitQueue *const *queues, uint32_t count, bool all,
                          uint32_t ticks, void *many, void (*many_release)(void *many));

struct Console;

/**
 * @brief Block the running thread until something reaches a console's input
 *
 * Holds a reference to the console until the thread runs again, so the
 * console's slot cannot be used again under it.
 *
 * @param ticks How many ticks to wait at most, or THREAD_NO_DEADLINE
 * @return false if the time ran out first
 */
bool thread_wait_for_console(struct Console *console, uint32_t ticks);

/**
 * @brief Block the running thread, from inside the gate, for a number of ticks
 *
 * Nothing but the time wakes it. With THREAD_NO_DEADLINE it waits until its
 * process ends.
 *
 * @param ticks How many ticks to wait, or THREAD_NO_DEADLINE
 */
void thread_sleep(uint32_t ticks);

/* What a wait that a queued call ended was woken with. */
#define THREAD_CALLED 0xFFFFFFF1U

/**
 * @brief Take the memory for the calls queued to threads, at boot
 *
 * @return false when the frames could not be had
 */
bool thread_calls_boot(PhysAllocator *allocator);

/**
 * @brief Queue a call for a thread to make in its next alertable wait
 *
 * One that waits alertably now is woken for it, with THREAD_CALLED.
 *
 * @param routine Where in the program to call
 * @param argument What to pass
 * @return false when there is no memory for one more
 */
bool thread_call_queue(Thread *thread, uint32_t routine, uint32_t argument);

/**
 * @brief Take the oldest call queued to the running thread
 *
 * @return false when none is left
 */
bool thread_call_take(uint32_t *routine_out, uint32_t *argument_out);

/**
 * @brief Say whether a queued call ends the running thread's waits from here on
 */
void thread_set_alertable(bool alertable);

/**
 * @brief How many calls are queued, to every thread
 */
uint32_t thread_calls_live(void);

/**
 * @brief Block the current thread on a queue of the kernel log's readers,
 *        until the scheduler sees more logged (init_services_wake_readers)
 */
void thread_wait_for_log(WaitQueue *readers);

/**
 * @brief Block the current thread on a queue of the waiters for a component's
 *        end, until one ends or the machine shuts down (ADR-184)
 */
void thread_wait_for_ends(WaitQueue *waiters);

/**
 * @brief Block a component's thread until something comes to it (ADR-176)
 *
 * Untimed: a component waits for its next event for as long as it takes, and
 * only its own wake, or its process's end, takes it off the queue.
 */
void thread_wait_for_component(WaitQueue *waiting);

/**
 * @brief Wait as thread_wait_for_component does, for at most @p ticks (ADR-572)
 *
 * @return Whether the time passed before anything woke it
 */
bool thread_wait_for_component_timed(WaitQueue *waiting, uint32_t ticks);

/**
 * @brief Block a component's thread on a callee's queue until its call is answered
 *
 * Untimed, and woken only by the reply, which hands over its message info; with
 * callers NULL, a call to a component that has ended, nothing ever answers.
 *
 * @return The reply's message info
 */
uint32_t thread_wait_for_reply(WaitQueue *callers);

/**
 * @brief Block the running thread on a queue of the network's (ADR-702), until
 *        it is woken or a number of ticks has passed
 *
 * @param target What whoever wakes it has to know of it, kept in its wait
 * @param ticks How many ticks to wait at most, or THREAD_NO_DEADLINE
 * @return Whether the thread was woken, rather than the time running out
 */
bool thread_wait_for_network(WaitQueue *queue, uint32_t target, uint32_t ticks);

/**
 * @brief Take the memory every thread slot's x87 and SSE state is kept in
 *
 * Neither the thread table nor a kernel stack has the 512 bytes to spare: the
 * table is in the kernel's image, and calls into a program that nest as deep
 * as they may go use all of a stack but the room each has to leave.
 *
 * @return false when the frames could not be had
 */
bool thread_fpu_boot(PhysAllocator *allocator);

/**
 * @brief Take the pool of critical-section objects from frames at boot
 *
 * @return false when the frames could not be had
 */
bool thread_sections_boot(PhysAllocator *allocator);

/**
 * @brief Make a critical-section object for the running thread's process
 *
 * Windows 95 keeps a section's state in an object of its own and only names
 * it from the program's structure (ADR-160): the name this gives is what
 * the structure holds.
 *
 * @param address Where the program's structure is, to know it again by
 * @return The name, never 0 and never a TID, or 0 when the pool is full
 */
uint32_t thread_section_create(uint32_t address);

/**
 * @brief Whether a name is a live section of the running thread's process,
 *        made for a structure at an address
 */
bool thread_section_is(uint32_t name, uint32_t address);

/**
 * @brief Delete a section of the running thread's process
 *
 * One that threads still wait on is left for them, and for the reap.
 *
 * @return false when the name finds no section of the process
 */
bool thread_section_delete(uint32_t name);

/**
 * @brief Enter a section, waiting for it if another thread owns it
 *
 * @return false when the name finds no section of the process
 */
bool thread_section_enter(uint32_t name);

/**
 * @brief Leave a section the running thread owns, handing it to the thread
 *        that has waited longest when the last entry is left
 *
 * A thread that does not own it changes nothing.
 */
void thread_section_leave(uint32_t name);

/**
 * @brief How many critical-section objects exist, over every process
 */
uint32_t thread_sections_live(void);

/**
 * @brief Whether any blocked thread waits with a deadline
 */
bool thread_any_deadline(void);

/**
 * @brief Whether any thread waits for the network process or through it (ADR-702)
 */
bool thread_any_waits_for_network(void);

/**
 * @brief End every wait whose deadline is at or before a tick
 *
 * @param now The tick count
 * @param remaining Where the deadlines of the waits left are noted
 */
void thread_expire_deadlines(uint32_t now, Deadlines *remaining);

/**
 * @brief Give up one handle's hold on a thread
 *
 * A thread a handle kept is destroyed here when it has ended and this was the
 * last handle naming it, in its own process's arena, whichever process's
 * table held the handle.
 *
 * @param thread The thread the handle named
 */
void thread_drop_handle(Thread *thread);

/**
 * @brief Give a thread that has ended its exit code, and wake whoever waits
 *        for it, in any process
 */
void thread_end_with(Thread *thread, uint32_t exit_code);

/**
 * @brief Whether any thread slot, an ended thread kept for a handle included,
 *        belongs to the process
 */
bool thread_any_of(const Win32Process *process);

/**
 * @brief Zero one TLS slot in every thread of a process
 *
 * @param process The process
 * @param slot The slot, below THREAD_TLS_SLOTS
 */
void thread_clear_tls_slot(const Win32Process *process, uint32_t slot);

/**
 * @brief Destroy the threads of a process that CreateThread made, that have
 *        ended, and that no handle names any more
 *
 * A thread that ends cannot destroy itself: it is still on its own kernel
 * stack. So it is left for whoever next runs in its process to collect.
 *
 * @param process The process
 * @param space Its private arena, the loaded one
 */
void thread_reclaim_ended(const Win32Process *process, AddressSpace *space);

/* What thread_wait gives for a thread it cannot wait for. */
#define THREAD_WAIT_FAILED 0xFFFFFFFFU

/**
 * @brief Wait, from inside the gate, until another thread of the process returns
 *
 * Returns at once if it already has. Otherwise the running thread blocks
 * until it does, and other threads run meanwhile (spec section 11.6).
 *
 * @param tid The thread to wait for
 * @return What its start routine returned, or THREAD_WAIT_FAILED if the TID
 *         is the caller's own, names no thread of its process, or names one
 *         that ended without returning
 */
uint32_t thread_wait(uint32_t tid);

/**
 * @brief Make a thread the one FS and the last error refer to
 */
void thread_make_current(Thread *thread);

/**
 * @brief The running thread, or NULL when no program has one
 */
Thread *thread_current(void);

/**
 * @brief The live thread with a TID, or NULL
 */
Thread *thread_find(uint32_t tid);

/**
 * @brief Record the calling thread's last error code
 *
 * Only the entry points the API contract gives an error code for call this. A
 * successful call never clears the field: a program is entitled to read an
 * error it was told about earlier, after any number of calls that worked.
 */
void thread_set_last_error(uint32_t code);

/**
 * @brief The calling thread's last error code
 */
uint32_t thread_last_error(void);

/**
 * @brief Address of the current thread's block, for diagnostics
 */
uint32_t thread_block_address(void);

#ifdef __cplusplus
}
#endif

#endif /* _THREAD_H_ */
