/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "handles.h"

/*
 * An index and a handle value are different things and the conversion is the
 * whole of the encoding, so it lives in one place rather than being spelled
 * out at each use. Nothing outside this file is entitled to know that a handle
 * is an index at all.
 */
static uint32_t handle_for_index(size_t index)
{
    return (uint32_t) (WIN32_HANDLE_BASE + index * WIN32_HANDLE_STRIDE);
}

void win32_handle_table_init(Win32HandleTable *table)
{
    /* Written out rather than memset: this file is compiled for the host too,
     * where the kernel's own memset is not linked in. */
    for (size_t index = 0; index < WIN32_HANDLE_CAPACITY; index++) {
        table->entries[index].type = Win32HandleCharInput;
        table->entries[index].object = NULL;
        table->entries[index].used = false;
    }
}

uint32_t win32_handle_insert(Win32HandleTable *table, win32_handle_type_t type, void *object)
{
    for (size_t index = 0; index < WIN32_HANDLE_CAPACITY; index++) {
        if (table->entries[index].used) {
            continue;
        }

        table->entries[index].type = type;
        table->entries[index].object = object;
        table->entries[index].used = true;

        return handle_for_index(index);
    }

    return WIN32_HANDLE_NONE;
}

const Win32HandleEntry *win32_handle_lookup(const Win32HandleTable *table, uint32_t handle)
{
    /*
     * The value arrived from the application, so every property the encoding
     * gives it has to be proven again here: in range, on a stride boundary,
     * and naming an entry that is live. Subtracting first would wrap for the
     * small values a C runtime is most likely to try.
     */
    if (handle < WIN32_HANDLE_BASE) {
        return NULL;
    }

    uint32_t offset = handle - WIN32_HANDLE_BASE;

    if (offset % WIN32_HANDLE_STRIDE != 0) {
        return NULL;
    }

    uint32_t index = offset / WIN32_HANDLE_STRIDE;

    if (index >= WIN32_HANDLE_CAPACITY || !table->entries[index].used) {
        return NULL;
    }

    return &table->entries[index];
}
