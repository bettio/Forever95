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
 * kernel-abi.md requires at least 64 KiB, four byte aligned. This is the
 * figure ADR-007 picked. It is a reservation like any other, so it starts on
 * the 64 KiB allocation granularity, and it is committed whole, since nothing
 * grows it on demand: there is no guard page and no demand paging (ADR-054).
 */
#define THREAD_STACK_SIZE (256U * 1024U)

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

/**
 * @brief Create a process's first thread, with everything it owns
 *
 * Takes a pool slot, maps the slot's kernel stack, reserves and commits a user
 * stack, and commits a thread block page, which is filled in through its own
 * address: the process's space must be the loaded one.
 *
 * The stack takes the lowest free slot in the private arena, so this runs
 * after the program and its DLLs are placed, which leaves their preferred
 * bases and the slots just above the program to them (ADR-054).
 *
 * @param process The owning process
 * @param space Its private arena
 * @param[out] thread_out Receives the thread, ThreadNew
 * @return ThreadOk, or why nothing was created
 */
thread_error_t thread_create_primary(Win32Process *process, AddressSpace *space,
                                     Thread **thread_out);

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

/*
 * The flags a thread starts with: only the bit the processor always sets.
 * Interrupts stay off, since nothing handles one yet, and the direction flag is
 * clear as kernel-abi.md section 10 requires on entry.
 */
#define THREAD_INITIAL_EFLAGS 0x00000002U

/**
 * @brief Give a new thread the trap frame it is first entered through
 *
 * The frame sits at the top of the thread's kernel stack and returns to eip
 * at ring 0 with the flat kernel selectors, FS on the thread block, and ESP at
 * user_esp. Every general register is zero; the caller sets any it passes
 * something in.
 *
 * @return The frame, for the caller to fill in further
 */
TrapFrame *thread_set_entry(Thread *thread, uint32_t eip, uint32_t user_esp);

/**
 * @brief Run a new thread until it ends
 *
 * The caller's context is saved, the thread is made current, and its kernel
 * context is resumed: onto its kernel stack, and out through its trap frame.
 * Returns once the thread has called thread_exit.
 */
void thread_run(Thread *thread);

/**
 * @brief End the running thread and resume whoever ran it
 *
 * The thread keeps its slot, ThreadTerminated, until it is destroyed.
 */
__attribute__((noreturn)) void thread_exit(void);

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
