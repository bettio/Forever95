/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _THREAD_POOL_H_
#define _THREAD_POOL_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "fpu.h"
#include "kernel_context.h"
#include "kernel_stacks.h"
#include "trap_frame.h"
#include "wait_queue.h"

/*
 * The fixed limits of protected-runtime spec §9.2. A thread's slot in the pool
 * is also its kernel stack slot, so the pool is exactly as large as the kernel
 * stack window.
 */
#define THREAD_POOL_SIZE KERNEL_STACK_SLOTS
#define THREADS_PER_PROCESS 32U

/* Defined by the process layer; a thread only ever points at one. */
typedef struct Win32Process Win32Process;

typedef enum
{
    ThreadFree,
    ThreadNew,
    ThreadRunning,
    ThreadReady,
    ThreadParked,
    ThreadTerminated,
    ThreadBlocked,
    /* Queued for the kernel lock, which it is handed when its turn comes (ADR-350). */
    ThreadAwaitingKernel
} thread_state_t;

/*
 * How many calls into the program a thread can be inside at once: a DllMain
 * that loads a library whose DllMain loads another, and so on (ADR-058).
 */
/* What a ThreadBlocked thread waits for. */
typedef enum
{
    ThreadWaitNone,
    ThreadWaitThread,
    ThreadWaitSection,
    /* GetMessageA with nothing to retrieve, until a message or a timer's time (ADR-073). */
    ThreadWaitMessage,
    /* Sleep, until its time, which is all that ends it. */
    ThreadWaitSleep,
    /* WaitForSingleObject on an event, until it is set or the time runs out. */
    ThreadWaitObject,
    /* WaitForSingleObject on a process, until it ends or the time runs out. */
    ThreadWaitProcess,
    /* A read of a console's input, or a wait on it, until a record comes or the console ends. */
    ThreadWaitConsole,
    /* Init's read of the kernel log, until more is logged (ADR-174). */
    ThreadWaitLog,
    /* A component's wait for its next event, until one comes (ADR-176). */
    ThreadWaitComponent,
    /* Init's wait for a component of the boot's list to end (ADR-184). */
    ThreadWaitEnds,
    /* WaitForMultipleObjects, until one or all are signalled or the time runs out (ADR-223). */
    ThreadWaitMany,
    /* SuspendThread's hold, on the way into the program, until the last ResumeThread. */
    ThreadWaitSuspended,
    /* For room to ask the network process something, or for its answer, which is quick (ADR-702).
     */
    ThreadWaitNetwork
} thread_wait_kind_t;

/*
 * Whoever wakes the thread leaves the outcome here, so a waiter never has to
 * read what it waited on once it runs again: by then that may be gone.
 */
typedef struct
{
    thread_wait_kind_t kind;
    /* The TID or PID waited for, or the name of the critical section's queue. */
    uint32_t target;
    uint32_t result;
    /* The tick the wait gives up at, if it gives up at all, and whether it did. */
    bool has_deadline;
    uint32_t deadline;
    bool timed_out;
    /* Its places on the queues of what it waits for, if that has any (ADR-223). */
    WaitQueueLink link;
    /*
     * The machine-wide object a ThreadWaitObject wait holds a reference to,
     * kept until the thread runs again or is destroyed, so the object cannot
     * go away under it (shared_objects.h).
     */
    void *object;
    /* The console a ThreadWaitConsole wait holds a reference to, for the same reason. */
    void *console;
    /*
     * What a ThreadWaitMany wait holds, on the waiter's own kernel stack, and
     * how to give it back: a thread destroyed in the wait gives it back then.
     */
    void *many;
    void (*many_release)(void *many);
    /* Whether a ThreadWaitMany wait is for all of its objects, which no signal hands one to. */
    bool all;
    /* Whether a call queued to the thread ends the wait (thread_set_alertable). */
    bool alertable;
    /*
     * The request slot of a drive's volume the thread holds from taking it to
     * giving it back, waiting or not (volume.h): a thread destroyed holding
     * one gives it up then.
     */
    void *volume_slot;
    /*
     * The room it holds in the network process's region, and of which offer,
     * or 0 (net_client.c): a thread destroyed holding one gives it up then.
     */
    uint32_t network_room;
    /*
     * Whether it holds the profile calls' lock (kernel32/profile.c), which it
     * keeps across the waits its calls make: a thread destroyed holding it
     * gives it up then.
     */
    bool profile_lock;
    /*
     * The file mapping a CreateFileMappingA is filling from its file, which
     * no handle names yet (ADR-201): a thread destroyed in that wait gives
     * its reference back.
     */
    void *mapping;
    /*
     * The files a start from a drive is reading before the child is made
     * (ADR-200): a thread destroyed then gives their holds and frames back.
     */
    void *load_set;
    /*
     * A copy across drives in flight, on the thread's own kernel stack
     * (kernel32/file.c): a thread destroyed in its waits has its opens
     * closed and its frame freed.
     */
    void *file_copy;
    /*
     * The files a drive gave for the load the thread makes, a spawn's or a
     * LoadLibraryA's (process_spawn.h's ProcessDriveFiles), asked for before
     * the catalog; a DllMain's own load sets its own and puts this back.
     */
    const void *drive_files;
} ThreadWait;

/*
 * TLS_MINIMUM_AVAILABLE, which abi.h cannot give a host-built module. The
 * protected-runtime specification (section 12.2) asks for no more.
 */
#define THREAD_TLS_SLOTS 64U

/*
 * How deep calls into the program may nest: a message box opened by the
 * program from inside the Find box's notice is already six deep (Q24FIND's
 * box, Notepad's "Cannot find"), and WinRAR 2.00's installer goes eleven
 * deep while it installs, its pages' procedure sending to its controls and
 * they notifying it back, and fourteen when its last page's Ok is clicked.
 * The kernel stack's own reserve refuses a call before it runs out,
 * whatever this allows; at about 950 bytes a call, 24 leave it 7 KB.
 */
#define THREAD_USER_CALL_DEPTH 24

/*
 * A kernel continuation waiting for a call into the program to come back:
 * where to resume, the ring 0 stack the program enters on meanwhile, and what
 * the call returned.
 */
typedef struct
{
    KernelContext resume;
    uint32_t entry_stack;
    uint32_t result;
} ThreadUserCall;

/* A call QueueUserAPC left for a thread, whose memory thread.c gives and takes back. */
struct ThreadCall;

/*
 * Everything a thread owns. The user stack and the thread block are addresses
 * in the owning process's private arena; the kernel stack is in the shared
 * kernel window, at the thread's slot. A thread that is not running is its
 * saved kernel context, which resumes on that kernel stack, and a new one has
 * its first trap frame at the top of it (PRABI-1 sections 5 to 7).
 */
typedef struct Thread
{
    uint32_t tid;
    thread_state_t state;
    Win32Process *process;
    KernelStack kernel_stack;
    KernelContext context;
    TrapFrame *frame;
    uint32_t stack_base;
    uint32_t stack_size;
    /* The lowest page of it given so far: from here up it is all there. */
    uint32_t stack_low;
    uint32_t tib;
    ThreadUserCall user_calls[THREAD_USER_CALL_DEPTH];
    uint32_t user_call_depth;

    /* The KERNEL32 call the thread is inside, if any, for the entry points that change its frame.
     */
    TrapFrame *serving;

    /*
     * The record of the last fault handed to the thread's frames, and its
     * code: the fault's line is printed as it is delivered, so the end of an
     * exception that is still that fault says no more of it.
     */
    uint32_t fault_record;
    uint32_t fault_code;

#ifdef CONFIG_VM86
    /* The virtual-8086 run it is in, on that run's kernel stack, or NULL (ADR-270). */
    struct Vm86Run *vm86_run;
#endif

    /*
     * Where its x87 and SSE state is while it is not running, in memory taken
     * at boot (thread_fpu_boot). A thread that has never been switched away
     * from has none yet and starts with initialized registers (ADR-061).
     */
    FpuThreadState *fpu;
    bool fpu_valid;

    /*
     * Switched away inside the kernel, holding the kernel lock (ADR-352):
     * the space and the process it had loaded, which need not be its own,
     * and which it gets back exactly.
     */
    bool kernel_preempted;
    VmSpace *preempted_space;
    Win32Process *preempted_loaded;

    /* How deep it is in sections no switch may cut, kernel code that must be one step. */
    uint32_t no_switch_depth;

    /*
     * The control word it starts with, set after FNINIT; 0 keeps FNINIT's
     * 0x037F. A program's CreateThread threads start at 0x027F, 53-bit
     * precision, on Windows 95 (Q59X87).
     */
    uint16_t fpu_control;

    /* What SetThreadPriority last gave it, 0 until then: kept, not scheduled (ADR-207). */
    int32_t priority;

    ThreadWait wait;

    /* The calls queued to it, the oldest first, for its next alertable wait. */
    struct ThreadCall *calls;
    struct ThreadCall *last_call;

    /*
     * What its start routine returned or ExitThread was given; a thread ended
     * any other way has none.
     */
    uint32_t exit_code;
    bool returned;
    /*
     * TerminateThread has chosen it (thread_condemn): it ends itself, with
     * the code above, the next time it runs, and its stack outlives it.
     */
    bool condemned;

    /*
     * A thread CreateThread made lives while a handle names it or it runs,
     * and its slot is given back once neither holds (spec section 16.4). The
     * others last as long as their process.
     */
    bool reclaimable;
    uint32_t handle_refs;
    /* How many ResumeThreads it waits for before it is queued: 1 when made held. */
    uint32_t suspend_count;

    /* The threads waiting for it to end, woken by its return. */
    WaitQueue ended;

    /* Its value in each of its process's TLS slots, zero until it sets one. */
    uint32_t tls[THREAD_TLS_SLOTS];
} Thread;

typedef struct
{
    Thread threads[THREAD_POOL_SIZE];
    uint32_t last_tid;
} ThreadPool;

typedef enum
{
    ThreadPoolOk,
    ThreadPoolFull,
    ThreadPoolProcessFull
} thread_pool_error_t;

/**
 * @brief Start with every slot free
 */
void thread_pool_init(ThreadPool *pool);

/**
 * @brief Take a free slot for a new thread of a process
 *
 * The thread is ThreadNew, with a TID no other thread has had since the pool
 * was initialized: a slot that is reused gets a new one, so a stale TID can
 * never name the thread that replaced it.
 *
 * @param pool The pool
 * @param process The owning process
 * @param[out] thread_out Receives the thread
 * @return ThreadPoolOk, or which limit was reached
 */
thread_pool_error_t thread_pool_alloc(ThreadPool *pool, Win32Process *process, Thread **thread_out);

/**
 * @brief Give a thread's slot back
 */
void thread_pool_free(ThreadPool *pool, Thread *thread);

/**
 * @brief A thread's slot, which also selects its kernel stack
 */
uint32_t thread_pool_slot(const ThreadPool *pool, const Thread *thread);

/**
 * @brief The live thread with a TID
 *
 * @return The thread, or NULL if no slot in use has that TID
 */
Thread *thread_pool_find(ThreadPool *pool, uint32_t tid);

/**
 * @brief How many slots a process holds
 */
size_t thread_pool_count(const ThreadPool *pool, const Win32Process *process);

#ifdef __cplusplus
}
#endif

#endif /* _THREAD_POOL_H_ */
