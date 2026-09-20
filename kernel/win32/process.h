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

#include "handles.h"

typedef enum
{
    ProcessExited,
    ProcessFailed
} process_outcome_t;

/**
 * @brief Build the process state a program can observe
 *
 * Creates the three standard handles over their character devices. Must run
 * before the image is entered; nothing in the boot path does this, because
 * there is nothing per-process about booting.
 */
void process_init(void);

/**
 * @brief Resolve one of the standard handle selectors
 *
 * @param selector STD_INPUT_HANDLE, STD_OUTPUT_HANDLE or STD_ERROR_HANDLE, as
 *        an application passed it and so trusted for nothing
 * @param handle_out Receives the handle value
 * @return Whether the selector named a standard stream
 */
bool process_std_handle(uint32_t selector, uint32_t *handle_out);

/**
 * @brief Resolve a handle value an application passed in
 *
 * @param handle Value as received, trusted for nothing
 * @return The entry, or NULL when the value names no live object
 */
const Win32HandleEntry *process_find_handle(uint32_t handle);

/**
 * @brief Emit anything the application's output device is still holding
 *
 * Called on every path that ends the process, before the marker that reports
 * how it ended, so that a program's last unterminated line cannot appear in
 * the log after the report of its own termination.
 */
void process_flush_output(void);

/**
 * @brief Run the mapped image and come back when it has terminated
 *
 * The application is entered as a no-argument function on its own stack with
 * the flat data selectors, FS pointing at the thread block and the direction
 * flag clear. Nothing is built on the stack for it: the CRT asks for its
 * arguments through Win32 rather than finding them there.
 *
 * @param entry ImageBase + AddressOfEntryPoint
 * @param stack_top One past the highest byte of the application stack
 * @return ProcessExited, or ProcessFailed if the program reached an entry
 *         point that exists only so that images load
 */
process_outcome_t process_run_image(uint32_t entry, uint32_t stack_top);

/**
 * @brief The status the process terminated with
 */
uint32_t process_exit_code(void);

/**
 * @brief Terminate the process with a status
 *
 * Never returns to its caller: every frame between the call and where the
 * program was entered is abandoned.
 */
__attribute__((noreturn)) void process_exit(uint32_t code);

/**
 * @brief Report a Win32 entry point that exists only so images load
 *
 * Emits "K32_UNIMPLEMENTED: <name>" and ends the process as a failure. It
 * never returns as if the call had worked, because a caller that believed it
 * had would fail later and somewhere else.
 *
 * @param name Undecorated name of the entry point that was reached
 */
__attribute__((noreturn)) void process_unimplemented(const char *name);

#ifdef __cplusplus
}
#endif

#endif /* _PROCESS_H_ */
