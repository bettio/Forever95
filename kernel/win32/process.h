/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _PROCESS_H_
#define _PROCESS_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/**
 * @brief Called when the synthetic process has terminated
 *
 * The Win32 layer must never reach QEMU's debug exit port itself
 * (architecture.md section 5.10), so it reports termination and whoever is
 * observing decides what to do about it.
 */
typedef __attribute__((noreturn)) void (*process_exit_handler_t)(void);

/**
 * @brief Install the observer that termination is handed to
 */
void process_set_exit_handler(process_exit_handler_t handler);

/**
 * @brief Whether the process has terminated
 */
bool process_has_exited(void);

/**
 * @brief The status the process terminated with, meaningful once it has
 */
uint32_t process_exit_code(void);

/**
 * @brief Report a Win32 entry point that exists only so images load
 *
 * Emits "K32_UNIMPLEMENTED: <name>" and terminates the process as a failure.
 * It never returns as if the call had worked, because a caller that believed
 * it had would fail later and somewhere else.
 *
 * @param name Undecorated name of the entry point that was reached
 */
__attribute__((noreturn)) void process_unimplemented(const char *name);

#ifdef __cplusplus
}
#endif

#endif /* _PROCESS_H_ */
