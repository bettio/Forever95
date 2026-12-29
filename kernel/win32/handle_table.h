/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _HANDLE_TABLE_H_
#define _HANDLE_TABLE_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "address_space.h"
#include "char_device.h"
#include "handles.h"
#include "thread_pool.h"

/*
 * A process's handles: the table, the two devices behind the standard
 * streams, and the three slots that name those streams. The namespace and its
 * encoding belong to win32/handles; the table and its slots are the
 * process's (architecture.md sections 5.5 and 5.7, ADR-030).
 */
typedef struct ProcessHandles
{
    Win32HandleTable table;

    /*
     * stdin reads from bytes the boot handed over, and is an input that has
     * already ended when there were none. It refuses writes, which is what
     * makes WriteFile on stdin a refusal rather than a mistake (ADR-015).
     */
    CharDevice input;

    /*
     * One device behind both output streams. A console gives stdout and
     * stderr the same screen, and two independently buffered devices over one
     * UART could interleave halves of two lines.
     */
    CharDevice output;

    uint32_t input_handle;
    uint32_t output_handle;
    uint32_t error_handle;
} ProcessHandles;

/**
 * @brief Start a process's handles with the three standard streams
 *
 * stdin is an input that has already ended until handle_table_set_input.
 *
 * @return false if the three standard handles do not fit in the table
 */
bool handle_table_init(ProcessHandles *handles);

/**
 * @brief Give standard input something to read
 *
 * The bytes are not copied and have to stay where they are for as long as the
 * program runs.
 */
void handle_table_set_input(ProcessHandles *handles, const uint8_t *bytes, uint32_t length);

/**
 * @brief Resolve one of the standard handle selectors
 *
 * @param selector STD_INPUT_HANDLE, STD_OUTPUT_HANDLE or STD_ERROR_HANDLE
 * @param[out] handle_out Receives the handle the slot holds
 * @return false for any other selector
 */
bool handle_table_std_handle(const ProcessHandles *handles, uint32_t selector,
                             uint32_t *handle_out);

/**
 * @brief Point a standard handle slot at a value, which is not judged
 *
 * @return false for a selector that is not one of the three
 */
bool handle_table_set_std_handle(ProcessHandles *handles, uint32_t selector, uint32_t handle);

/**
 * @brief Close a handle, and drop the thread, process or object reference it
 *        held if it named one
 *
 * @return false when the value names no open handle
 */
bool handle_table_close(ProcessHandles *handles, uint32_t handle);

/**
 * @brief Look up an open handle of any type
 *
 * @return The entry, or NULL
 */
const Win32HandleEntry *handle_table_find(const ProcessHandles *handles, uint32_t handle);

/**
 * @brief Look up an open handle that names a character device
 *
 * @return The entry, or NULL for a closed handle or one of another type
 */
const Win32HandleEntry *handle_table_find_device(const ProcessHandles *handles, uint32_t handle);

/**
 * @brief Look up an open handle that names a stream of characters
 *
 * A character device, a console's input or one of its screen buffers: what
 * has no end, no position and no file information.
 *
 * @return The entry, or NULL for a closed handle or one of another type
 */
const Win32HandleEntry *handle_table_find_char(const ProcessHandles *handles, uint32_t handle);

/**
 * @brief Look up an open handle that names a console's input
 *
 * @return The console, or NULL for a closed handle or one of another type
 */
struct Console *handle_table_find_console_input(const ProcessHandles *handles, uint32_t handle);

/**
 * @brief Look up an open handle that names a console's screen buffer
 *
 * @return The buffer, or NULL for a closed handle or one of another type
 */
struct ConsoleBuffer *handle_table_find_console_output(const ProcessHandles *handles,
                                                       uint32_t handle);

/**
 * @brief Look up an open handle that names a thread
 *
 * @return The thread, or NULL for a closed handle or one of another type
 */
Thread *handle_table_find_thread(const ProcessHandles *handles, uint32_t handle);

/**
 * @brief Copy a handle into a table, its own or another process's, holding
 *        what it names once more
 *
 * A standard device stays in its own process's table.
 *
 * @param inheritable Whether the copy goes to a child started with
 *        bInheritHandles
 * @return The copy's value in the table it went to, or WIN32_HANDLE_NONE
 */
uint32_t handle_table_copy(ProcessHandles *from, uint32_t handle, ProcessHandles *to,
                           bool inheritable);

/**
 * @brief Say whether a child started with bInheritHandles gets a handle
 */
bool handle_table_set_inheritable(ProcessHandles *handles, uint32_t handle, bool inheritable);

/**
 * @brief Give a handle the access DuplicateHandle asked for, narrower than its object's
 */
bool handle_table_narrow(ProcessHandles *handles, uint32_t handle, uint32_t access);

/**
 * @brief Make GetConsoleMode refuse a handle, as it does CON opened to write
 */
bool handle_table_set_modeless(ProcessHandles *handles, uint32_t handle);

/**
 * @brief Make @p handle, a console's, the process's standard one for @p selector
 *
 * A program hands its standard handles to a child through STARTUPINFO, so a
 * child inherits them (PROVISIONAL: as their documentation has it; no run has
 * looked at the mark on Windows 95).
 */
void handle_table_give_std_handle(ProcessHandles *handles, uint32_t selector, uint32_t handle);

/**
 * @brief Give a child its parent's inheritable handles, at the same values
 */
void handle_table_inherit(ProcessHandles *child, const ProcessHandles *parent);

/**
 * @brief The process a handle names, whichever process that is
 *
 * @return The process, or NULL when the value names no process handle
 */
Win32Process *handle_table_find_process(const ProcessHandles *handles, uint32_t handle);

/**
 * @brief Look up an open handle that names a machine-wide object of a type
 *
 * @return The object, a SharedObject, or NULL for a closed handle or one of
 *         another type
 */
void *handle_table_find_object(const ProcessHandles *handles, uint32_t handle,
                               win32_handle_type_t type);

/**
 * @brief Give back every machine-wide object reference a process's handles
 *        hold, as its reap does
 *
 * The handles themselves go with the table, which the next process in the
 * slot makes anew.
 */
void handle_table_release_objects(ProcessHandles *handles);

/**
 * @brief Close every handle to a socket that a process has, at its end or
 *        when it is done with Winsock
 *
 * A connection nobody else has is cut, as on Windows 95 (Q114EXT).
 *
 * @return How many there were
 */
uint32_t handle_table_close_sockets(ProcessHandles *handles);

/**
 * @brief Open a second handle to what an open one names, as DuplicateHandle
 * does: a thread or object handle holds one more reference
 *
 * @return The new handle, or WIN32_HANDLE_NONE when the value names no open
 *         handle or the table is full
 */
uint32_t handle_table_duplicate(ProcessHandles *handles, uint32_t handle);

/**
 * @brief Open a new handle to an object
 *
 * @return The handle, or WIN32_HANDLE_NONE when the table is full
 */
uint32_t handle_table_add(ProcessHandles *handles, win32_handle_type_t type, void *object);

/**
 * @brief Push out whatever the output device still holds
 */
void handle_table_flush_output(ProcessHandles *handles);

#ifdef __cplusplus
}
#endif

#endif /* _HANDLE_TABLE_H_ */
