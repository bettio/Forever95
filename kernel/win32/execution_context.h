/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _EXECUTION_CONTEXT_H_
#define _EXECUTION_CONTEXT_H_

#ifdef __cplusplus
extern "C" {
#endif

#include "thread_pool.h"

/*
 * Two questions the kernel used to answer with one pointer, and they are not
 * the same (ADR-064):
 * - on whose behalf is the kernel running? The process of the thread that is
 *   running, and nothing else. A thread that has not started, parked, blocked
 *   or ended is not running, and the controller is not a thread.
 * - whose directory is loaded? Whichever process the controller or the
 *   scheduler last loaded, which may be one no thread of is running, such as a
 *   process being built.
 */

/**
 * @brief The process the running thread belongs to
 *
 * When no thread is running, this is the process a test impersonates, or
 * NULL. A kernel that never impersonates therefore has no current process
 * outside its threads, and whatever it does for a process there it has to say
 * which one.
 *
 * @return The current process, or NULL
 */
Win32Process *process_current(void);

/**
 * @brief Load a process's directory, or the kernel's for NULL
 *
 * Does nothing when that directory is already the loaded one. The loader
 * writes a program's image, parameters and thread blocks through their own
 * addresses, so it loads the process it is building first.
 *
 * @param process The process, or NULL for the kernel's own directory
 */
void execution_context_load_space(Win32Process *process);

/**
 * @brief The process whose directory is loaded, or NULL for the kernel's
 */
Win32Process *execution_context_loaded(void);

/**
 * @brief Say that a process has gone, so nothing refers to it any more
 *
 * Loads the kernel's directory if the process's was loaded.
 */
void execution_context_forget(const Win32Process *process);

/**
 * @brief Act for a process from outside its threads; for tests only
 *
 * Some suites call KERNEL32 bodies themselves, to pass arguments no compiler
 * emits, or read a process's state after it has stopped. This makes that
 * process current while no thread runs, and loads its directory. A running
 * thread always wins over it.
 *
 * @param process The process to act for, or NULL to stop
 */
void execution_context_impersonate(Win32Process *process);

/**
 * @brief The space loaded now and the process it is recorded for, as they are
 *
 * For a thread switched away inside the kernel, which gets exactly these back
 * (ADR-352), whatever process it belongs to.
 */
void execution_context_save(VmSpace **space_out, Win32Process **loaded_out);

/**
 * @brief Load what execution_context_save() gave, CR3 reloaded even when it is
 *        loaded already
 *
 * @return Whether it was another space than the one loaded
 */
bool execution_context_restore(VmSpace *space, Win32Process *loaded);

#ifdef __cplusplus
}
#endif

#endif /* _EXECUTION_CONTEXT_H_ */
