/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _KERNEL_STACKS_H_
#define _KERNEL_STACKS_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "vm.h"

/*
 * One slot per thread in the pool, each a non-present guard page followed by
 * the stack, so running off the bottom of a stack faults instead of writing
 * over the one below it (protected-runtime spec §10.1, PRABI-1 §5).
 *
 * 32 KiB: each call into the program a message nests takes about 950 bytes
 * here, and WinRAR 2.00's installer, its last page's Ok clicked, nests
 * fourteen deep and found 16 KiB too few (1.6 KB left).
 */
#define KERNEL_STACK_SIZE 0x8000U
#define KERNEL_STACK_GUARD_SIZE VM_PAGE_SIZE
#define KERNEL_STACK_SLOT_SIZE (KERNEL_STACK_GUARD_SIZE + KERNEL_STACK_SIZE)
#define KERNEL_STACK_SLOTS 64U

_Static_assert(KERNEL_STACK_SLOTS *KERNEL_STACK_SLOT_SIZE == VM_KERNEL_STACKS_SIZE,
               "the slots fill the kernel stack window exactly");
_Static_assert((VM_KERNEL_STACKS_BASE >> 22) ==
                   ((VM_KERNEL_STACKS_BASE + VM_KERNEL_STACKS_SIZE - 1) >> 22),
               "the window is inside one page table, created once at boot");

typedef enum
{
    KernelStackOk,
    KernelStackBadSlot,
    KernelStackInUse,
    KernelStackNoMemory
} kernel_stack_error_t;

typedef struct
{
    uint32_t base;
    uint32_t top;
} KernelStack;

/**
 * @brief Create the window's page table in the kernel space
 *
 * Must run before any process space is created, since each one copies the
 * kernel's directory entries once.
 */
bool kernel_stacks_init(VmSpace *kernel);

/**
 * @brief Where a slot's stack lives, mapped or not
 */
KernelStack kernel_stack_of(uint32_t slot);

/**
 * @brief Back a slot's stack with fresh frames, supervisor read-write
 *
 * @param kernel The kernel space, whose shared table holds the window
 * @param slot The slot, below KERNEL_STACK_SLOTS
 * @param[out] stack_out Receives the stack's bounds
 * @return KernelStackOk, or why nothing was mapped
 */
kernel_stack_error_t kernel_stack_map(VmSpace *kernel, uint32_t slot, KernelStack *stack_out);

/**
 * @brief Unmap a slot's stack and free its frames
 */
void kernel_stack_unmap(VmSpace *kernel, uint32_t slot);

#ifdef __cplusplus
}
#endif

#endif /* _KERNEL_STACKS_H_ */
