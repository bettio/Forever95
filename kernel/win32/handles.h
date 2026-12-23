/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _HANDLES_H_
#define _HANDLES_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "object_pool.h"

/*
 * The per-process pool the protected-runtime specification fixes as
 * MAX_HANDLES_PER_PROCESS: three standard streams leave the rest to thread
 * handles, which a program opens one per CreateThread. The table is a fixed
 * array because a handle namespace that cannot grow cannot leak.
 */
#define WIN32_HANDLE_CAPACITY 128

/*
 * Handle values are opaque and must never be 0, 1 or 2 (ADR-012): the
 * historical C runtime would otherwise be able to mistake one for a file
 * descriptor and get away with it. They start well clear of those, and 0 is
 * left free deliberately so that it can mean "no handle" everywhere inside the
 * kernel without ever colliding with a real one.
 *
 * The low bits name the slot and the bits above them its generation
 * (ADR-066), which is 0 the first time a slot is used: so a boot's first
 * handles are still 0x104, 0x108 and 0x10C. A closed value never names
 * anything again. The top bits stay clear, so no value is negative or
 * INVALID_HANDLE_VALUE.
 */
#define WIN32_HANDLE_BASE 0x104
#define WIN32_HANDLE_STRIDE 4
#define WIN32_HANDLE_NONE 0
#define WIN32_HANDLE_SLOT_BITS 12

typedef enum
{
    Win32HandleCharInput,
    Win32HandleCharOutput,
    Win32HandleThread,
    Win32HandleProcess,
    /* Machine-wide objects (shared_objects.h): each such handle holds one of its references. */
    Win32HandleEvent,
    Win32HandleMapping,
    /* A console's input, and one of its screen buffers (console.h): each holds what it names. */
    Win32HandleConsoleInput,
    Win32HandleConsoleOutput,
    /* An open file (file_object.h): each holds one of its references. */
    Win32HandleFile,
    /* A search FindFirstFileA started (file_object.h), which no other handle names. */
    Win32HandleFind,
    /* Machine-wide objects too, as events are (ADR-223). */
    Win32HandleMutex,
    Win32HandleSemaphore,
    /* A watch on a folder (ADR-224). */
    Win32HandleChange,
    /* Toolhelp's snapshot of the running programs (ADR-232), which no other handle names. */
    Win32HandleSnapshot,
    /* A virtual device driver opened by its name, \\.\VWIN32 (ADR-601). It holds nothing. */
    Win32HandleDriver,
    /* A socket of the network process's (sockets.h, ADR-703). */
    Win32HandleSocket
} win32_handle_type_t;

typedef struct
{
    win32_handle_type_t type;
    void *object;
    /* Whether a child started with bInheritHandles gets it, at the same value. */
    bool inheritable;
    /*
     * Whether DuplicateHandle gave this handle an access of its own, which a
     * file's calls then hold it to rather than its open's (ADR-197).
     */
    bool narrowed;
    uint32_t access;
    /*
     * Whether GetConsoleMode refuses it (6): a screen buffer opened by the
     * name CON to write, which CONOUT$ is not (Q75FIO2 con, Q64CON con_out).
     */
    bool modeless;
} Win32HandleEntry;

/*
 * The pool points into the table's own arrays, so a table works where it was
 * initialized and must not be copied.
 */
typedef struct
{
    ObjectPool pool;
    ObjectPoolSlot slots[WIN32_HANDLE_CAPACITY];
    Win32HandleEntry entries[WIN32_HANDLE_CAPACITY];
} Win32HandleTable;

/**
 * @brief Empty a handle table, invalidating every value it had issued
 *
 * @param table Table to reset
 */
void win32_handle_table_init(Win32HandleTable *table);

/**
 * @brief Insert an object and return the handle value naming it
 *
 * @param table Table to insert into
 * @param type Object type the handle dispatches to
 * @param object Object the handle names, kept by reference
 * @return The handle value, or WIN32_HANDLE_NONE when the table is full
 */
uint32_t win32_handle_insert(Win32HandleTable *table, win32_handle_type_t type, void *object);

/**
 * @brief Insert an object under a value decided elsewhere
 *
 * What a child inherits keeps its parent's value, generation included.
 *
 * @param handle The value it is to have, as handed out by some table
 * @param entry What the value is to name, copied
 * @return Whether the value now names it; false when the value is not one a
 *         table issues, or its slot is taken or past that generation
 */
bool win32_handle_insert_at(Win32HandleTable *table, uint32_t handle,
                            const Win32HandleEntry *entry);

/**
 * @brief Say whether a child started with bInheritHandles gets a handle
 *
 * @return false when the value names no live entry
 */
bool win32_handle_set_inheritable(Win32HandleTable *table, uint32_t handle, bool inheritable);

/**
 * @brief Give an entry the access DuplicateHandle asked for, or take its own back
 *
 * @return false when the value names nothing
 */
bool win32_handle_set_access(Win32HandleTable *table, uint32_t handle, bool narrowed,
                             uint32_t access);

/**
 * @brief Say whether GetConsoleMode refuses an entry
 *
 * @return false when the value names nothing
 */
bool win32_handle_set_modeless(Win32HandleTable *table, uint32_t handle, bool modeless);

/**
 * @brief Visit every live entry of a table with the value that names it
 */
void win32_handle_table_each(const Win32HandleTable *table,
                             void (*visit)(const Win32HandleEntry *entry, uint32_t value,
                                           void *context),
                             void *context);

/**
 * @brief Resolve a handle value received from an application
 *
 * @param table Table to search
 * @param handle Value as the application passed it, trusted for nothing
 * @return The entry, or NULL when the value names no live object
 */
const Win32HandleEntry *win32_handle_lookup(const Win32HandleTable *table, uint32_t handle);

/**
 * @brief Stop a handle value from naming its object
 *
 * The object itself is untouched: the table only ever held it by reference.
 * The slot becomes free, and a later insert that reuses it issues a value of
 * its own: the closed one never names anything again.
 *
 * @param table Table to remove from
 * @param handle Value as the application passed it, trusted for nothing
 * @return Whether the value named a live entry
 */
bool win32_handle_remove(Win32HandleTable *table, uint32_t handle);

/**
 * @brief Close every open handle, each entry handed to release first
 *
 * @param release Called with each Win32HandleEntry, or NULL
 * @param context Passed to release
 */
void win32_handle_table_release(Win32HandleTable *table,
                                void (*release)(void *entry, void *context), void *context);

#ifdef __cplusplus
}
#endif

#endif /* _HANDLES_H_ */
