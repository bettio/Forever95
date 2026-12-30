/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _SECTIONS_H_
#define _SECTIONS_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "phys.h"
#include "thread_pool.h"

/* Critical sections, not a PE file's (ADR-160). */

/**
 * @brief Take the pool of critical-section objects from frames at boot
 *
 * @return false when the frames could not be had
 */
bool sections_boot(PhysAllocator *allocator);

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
uint32_t section_create(uint32_t address);

/**
 * @brief Whether a name is a live section of the running thread's process,
 *        made for a structure at an address
 */
bool section_is(uint32_t name, uint32_t address);

/**
 * @brief Delete a section of the running thread's process
 *
 * One that threads still wait on is left for them, and for the reap.
 *
 * @return false when the name finds no section of the process
 */
bool section_delete(uint32_t name);

/**
 * @brief Enter a section that the program's table does not have, waiting for
 *        it if another thread owns it
 *
 * @return false when the name finds no such section of the process
 */
bool section_enter(uint32_t name);

/**
 * @brief Leave a section the running thread owns, handing it to the thread
 *        that has waited longest when the last entry is left
 *
 * Likewise for those that the program's table does not have. A thread that
 * does not own it changes nothing.
 */
void section_leave(uint32_t name);

/**
 * @brief Wait for a section of the program's table that another thread has
 *        (SYSCALL_SECTION_WAIT)
 *
 * @return false when the name finds no such section of the process
 */
bool section_wait(uint32_t name);

/**
 * @brief Give a section of the program's table to the thread that has waited
 *        longest, or to the next that asks (SYSCALL_SECTION_NEXT)
 */
void section_next(uint32_t name);

/**
 * @brief How many critical-section objects exist, over every process
 */
uint32_t sections_live(void);

/**
 * @brief Delete every section a process has, once its threads are gone
 */
void sections_release(const Win32Process *process);

#ifdef __cplusplus
}
#endif

#endif /* _SECTIONS_H_ */
