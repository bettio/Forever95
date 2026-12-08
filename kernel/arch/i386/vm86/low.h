/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _VM86_LOW_H_
#define _VM86_LOW_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

#include "phys.h"
#include "vm.h"

/** What real-mode code addresses, the HMA aside. */
#define VM86_LOW_SIZE 0x00100000U

/**
 * A process's own low megabyte (ADR-271): a first page table of its own,
 * whose first 256 entries are user pages over one zeroed megabyte and whose
 * others are the kernel's. All zero is none.
 */
typedef struct Vm86Low
{
    PhysRange table;
    PhysRange memory;
} Vm86Low;

/**
 * @brief Serve SYSCALL_LOW_MEGABYTE for a space: its own low megabyte, once
 *
 * @return 0, also for a space that has one already, or ERROR_NOT_ENOUGH_MEMORY
 */
uint32_t vm86_low_give(VmSpace *space, Vm86Low *low);

/**
 * @brief Put the kernel's first table back in the directory and give the frames back
 *
 * Stops the machine if the private table's upper entries are no longer the
 * kernel's: nothing may have changed them.
 */
void vm86_low_release(VmSpace *space, Vm86Low *low);

#ifdef __cplusplus
}
#endif

#endif /* _VM86_LOW_H_ */
