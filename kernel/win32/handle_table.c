/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "handle_table.h"

#include "abi.h"
#include "console.h"
#include "file_object.h"
#include "process.h"
#include "shared_objects.h"
#include "socket_pending.h"
#include "sockets.h"
#include "thread.h"
#include "toolhelp.h"

static bool names_object(win32_handle_type_t type)
{
    return type == Win32HandleEvent || type == Win32HandleMapping || type == Win32HandleMutex ||
           type == Win32HandleSemaphore || type == Win32HandleChange;
}

static bool names_device(win32_handle_type_t type)
{
    return type == Win32HandleCharInput || type == Win32HandleCharOutput;
}

static bool names_console(win32_handle_type_t type)
{
    return type == Win32HandleConsoleInput || type == Win32HandleConsoleOutput;
}

/* What a handle to a console's input or screen buffer, to a file or to a socket held, given back.
 */
static void release_console(const Win32HandleEntry *entry)
{
    if (entry->type == Win32HandleConsoleInput) {
        console_release(entry->object);
    }
    if (entry->type == Win32HandleConsoleOutput) {
        console_buffer_release(entry->object);
    }
    if (entry->type == Win32HandleFile) {
        file_object_handle_closed(entry->object);
    }
    if (entry->type == Win32HandleFind) {
        file_object_release(entry->object);
    }
    if (entry->type == Win32HandleSnapshot) {
        toolhelp_release(entry->object);
    }
    if (entry->type == Win32HandleSocket) {
        socket_release(entry->object);
    }
}

bool handle_table_init(ProcessHandles *handles)
{
    win32_handle_table_init(&handles->table);

    char_device_init_input(&handles->input, NULL, 0);
    char_device_init(&handles->output, true);

    handles->input_handle =
        win32_handle_insert(&handles->table, Win32HandleCharInput, &handles->input);
    handles->output_handle =
        win32_handle_insert(&handles->table, Win32HandleCharOutput, &handles->output);

    /*
     * stderr is a second handle over the same device rather than the same
     * value twice: a program is entitled to tell them apart, and only the
     * device behind them is shared.
     */
    handles->error_handle =
        win32_handle_insert(&handles->table, Win32HandleCharOutput, &handles->output);

    return handles->input_handle != WIN32_HANDLE_NONE &&
           handles->output_handle != WIN32_HANDLE_NONE &&
           handles->error_handle != WIN32_HANDLE_NONE;
}

void handle_table_set_input(ProcessHandles *handles, const uint8_t *bytes, uint32_t length)
{
    char_device_init_input(&handles->input, bytes, length);
}

bool handle_table_std_handle(const ProcessHandles *handles, uint32_t selector, uint32_t *handle_out)
{
    switch (selector) {
    case STD_INPUT_HANDLE:
        *handle_out = handles->input_handle;
        return true;

    case STD_OUTPUT_HANDLE:
        *handle_out = handles->output_handle;
        return true;

    case STD_ERROR_HANDLE:
        *handle_out = handles->error_handle;
        return true;

    default:
        return false;
    }
}

bool handle_table_set_std_handle(ProcessHandles *handles, uint32_t selector, uint32_t handle)
{
    switch (selector) {
    case STD_INPUT_HANDLE:
        handles->input_handle = handle;
        return true;

    case STD_OUTPUT_HANDLE:
        handles->output_handle = handle;
        return true;

    case STD_ERROR_HANDLE:
        handles->error_handle = handle;
        return true;

    default:
        return false;
    }
}

bool handle_table_close(ProcessHandles *handles, uint32_t handle)
{
    const Win32HandleEntry *entry = win32_handle_lookup(&handles->table, handle);

    if (entry == NULL) {
        return false;
    }

    if (entry->type == Win32HandleSocket) {
        socket_pending_closed(handles, handle);
    }

    Thread *thread = entry->type == Win32HandleThread ? (Thread *) entry->object : NULL;
    Win32Process *process = entry->type == Win32HandleProcess ? entry->object : NULL;
    SharedObject *object = names_object(entry->type) ? entry->object : NULL;
    Win32HandleEntry console = *entry;

    win32_handle_remove(&handles->table, handle);
    release_console(&console);

    if (thread != NULL) {
        thread_drop_handle(thread);
    }

    if (process != NULL) {
        process_drop(process);
    }

    if (object != NULL) {
        shared_objects_release(shared_objects_machine(), object);
    }

    return true;
}

const Win32HandleEntry *handle_table_find(const ProcessHandles *handles, uint32_t handle)
{
    return win32_handle_lookup(&handles->table, handle);
}

const Win32HandleEntry *handle_table_find_device(const ProcessHandles *handles, uint32_t handle)
{
    const Win32HandleEntry *entry = handle_table_find(handles, handle);

    if (entry == NULL || !names_device(entry->type)) {
        return NULL;
    }

    return entry;
}

const Win32HandleEntry *handle_table_find_char(const ProcessHandles *handles, uint32_t handle)
{
    const Win32HandleEntry *entry = handle_table_find(handles, handle);

    if (entry == NULL || (!names_device(entry->type) && !names_console(entry->type))) {
        return NULL;
    }

    return entry;
}

Console *handle_table_find_console_input(const ProcessHandles *handles, uint32_t handle)
{
    const Win32HandleEntry *entry = handle_table_find(handles, handle);

    if (entry == NULL || entry->type != Win32HandleConsoleInput) {
        return NULL;
    }

    return (Console *) entry->object;
}

ConsoleBuffer *handle_table_find_console_output(const ProcessHandles *handles, uint32_t handle)
{
    const Win32HandleEntry *entry = handle_table_find(handles, handle);

    if (entry == NULL || entry->type != Win32HandleConsoleOutput) {
        return NULL;
    }

    return (ConsoleBuffer *) entry->object;
}

Win32Process *handle_table_find_process(const ProcessHandles *handles, uint32_t handle)
{
    const Win32HandleEntry *entry = handle_table_find(handles, handle);

    if (entry == NULL || entry->type != Win32HandleProcess) {
        return NULL;
    }

    return (Win32Process *) entry->object;
}

Thread *handle_table_find_thread(const ProcessHandles *handles, uint32_t handle)
{
    const Win32HandleEntry *entry = handle_table_find(handles, handle);

    if (entry == NULL || entry->type != Win32HandleThread) {
        return NULL;
    }

    return (Thread *) entry->object;
}

void *handle_table_find_object(const ProcessHandles *handles, uint32_t handle,
                               win32_handle_type_t type)
{
    const Win32HandleEntry *entry = handle_table_find(handles, handle);

    if (entry == NULL || entry->type != type || !names_object(type)) {
        return NULL;
    }

    return entry->object;
}

static void release_object(void *entry, void *context)
{
    const Win32HandleEntry *handle = entry;

    (void) context;

    if (names_object(handle->type)) {
        shared_objects_release(shared_objects_machine(), handle->object);
    }
    if (handle->type == Win32HandleProcess) {
        process_drop(handle->object);
    }
    if (handle->type == Win32HandleThread) {
        thread_drop_handle(handle->object);
    }
    release_console(handle);
}

void handle_table_release_objects(ProcessHandles *handles)
{
    win32_handle_table_release(&handles->table, release_object, NULL);
}

typedef struct
{
    ProcessHandles *handles;
    uint32_t closed;
} SocketsClosing;

static void close_if_socket(const Win32HandleEntry *entry, uint32_t value, void *context)
{
    SocketsClosing *closing = context;

    if (entry->type != Win32HandleSocket) {
        return;
    }
    socket_abandoned(entry->object);
    (void) handle_table_close(closing->handles, value);
    closing->closed++;
}

uint32_t handle_table_close_sockets(ProcessHandles *handles)
{
    SocketsClosing closing = {.handles = handles};

    win32_handle_table_each(&handles->table, close_if_socket, &closing);

    return closing.closed;
}

/* One more handle names what an entry names, in whichever table. */
static void hold_entry(const Win32HandleEntry *entry)
{
    if (entry->type == Win32HandleThread) {
        ((Thread *) entry->object)->handle_refs++;
    }

    if (entry->type == Win32HandleProcess) {
        process_hold(entry->object);
    }

    if (names_object(entry->type)) {
        shared_objects_hold(entry->object);
    }

    if (entry->type == Win32HandleConsoleInput) {
        console_hold(entry->object);
    }

    if (entry->type == Win32HandleConsoleOutput) {
        console_buffer_hold(entry->object);
    }

    if (entry->type == Win32HandleFile) {
        file_object_hold(entry->object);
    }

    if (entry->type == Win32HandleSocket) {
        socket_hold(entry->object);
    }
}

/*
 * Only what any process may hold is copied: a standard device is the
 * process's own, so a value naming one is refused rather than handed to a
 * table that would outlive it (PROVISIONAL). A console's handles are copied
 * as any object's (PROVISIONAL). A search, and a Toolhelp snapshot, are no
 * objects of the system's and are never copied (PROVISIONAL).
 */
static bool shareable(const Win32HandleEntry *entry)
{
    return !names_device(entry->type) && entry->type != Win32HandleFind &&
           entry->type != Win32HandleSnapshot;
}

void handle_table_give_std_handle(ProcessHandles *handles, uint32_t selector, uint32_t handle)
{
    (void) handle_table_set_inheritable(handles, handle, true);
    handle_table_set_std_handle(handles, selector, handle);
}

uint32_t handle_table_duplicate(ProcessHandles *handles, uint32_t handle)
{
    return handle_table_copy(handles, handle, handles, false);
}

uint32_t handle_table_copy(ProcessHandles *from, uint32_t handle, ProcessHandles *to,
                           bool inheritable)
{
    const Win32HandleEntry *entry = handle_table_find(from, handle);

    if (entry == NULL || (from != to && !shareable(entry))) {
        return WIN32_HANDLE_NONE;
    }

    uint32_t copy = handle_table_add(to, entry->type, entry->object);

    if (copy != WIN32_HANDLE_NONE) {
        hold_entry(entry);
        win32_handle_set_inheritable(&to->table, copy, inheritable);
        win32_handle_set_access(&to->table, copy, entry->narrowed, entry->access);
        win32_handle_set_modeless(&to->table, copy, entry->modeless);
    }

    return copy;
}

bool handle_table_set_inheritable(ProcessHandles *handles, uint32_t handle, bool inheritable)
{
    return win32_handle_set_inheritable(&handles->table, handle, inheritable);
}

bool handle_table_narrow(ProcessHandles *handles, uint32_t handle, uint32_t access)
{
    return win32_handle_set_access(&handles->table, handle, true, access);
}

bool handle_table_set_modeless(ProcessHandles *handles, uint32_t handle)
{
    return win32_handle_set_modeless(&handles->table, handle, true);
}

/*
 * The child's table gets every inheritable entry of its parent's at the same
 * value, generation and all, each holding its object as the parent's does. A
 * value the child's own standard handles already have is left to them.
 */
typedef struct
{
    const ProcessHandles *parent;
    ProcessHandles *child;
} Inheritance;

static void inherit_entry(const Win32HandleEntry *entry, uint32_t value, void *context)
{
    Inheritance *inheritance = context;

    if (entry->inheritable && shareable(entry) &&
        win32_handle_insert_at(&inheritance->child->table, value, entry)) {
        hold_entry(entry);
    }
}

void handle_table_inherit(ProcessHandles *child, const ProcessHandles *parent)
{
    Inheritance inheritance = {parent, child};

    win32_handle_table_each(&parent->table, inherit_entry, &inheritance);
}

uint32_t handle_table_add(ProcessHandles *handles, win32_handle_type_t type, void *object)
{
    return win32_handle_insert(&handles->table, type, object);
}

void handle_table_flush_output(ProcessHandles *handles)
{
    char_device_flush(&handles->output);
}
