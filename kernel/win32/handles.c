/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "handles.h"

/*
 * Every handle in a table is the process's own, so the pool's owner is the
 * table and does not tell entries apart.
 */
#define TABLE_OWNER 0U

#define SLOT_MASK ((1U << WIN32_HANDLE_SLOT_BITS) - 1U)

_Static_assert(WIN32_HANDLE_BASE + WIN32_HANDLE_CAPACITY * WIN32_HANDLE_STRIDE <= SLOT_MASK,
               "every slot's value fits below the generation");
_Static_assert(OBJECT_POOL_GENERATION_MAX < (1U << (32 - WIN32_HANDLE_SLOT_BITS - 4)),
               "the top four bits of a value stay clear");

/*
 * A reference and a handle value are different things and the conversion is
 * the whole of the encoding, so it lives in one place rather than being
 * spelled out at each use. Nothing outside this file is entitled to know that
 * a handle is a slot at all.
 */
static uint32_t handle_for_ref(ObjectPoolRef ref)
{
    return (ref.generation << WIN32_HANDLE_SLOT_BITS) |
           (uint32_t) (WIN32_HANDLE_BASE + ref.index * WIN32_HANDLE_STRIDE);
}

/*
 * The value arrived from the application, so every property the encoding gives
 * it has to be proven again here: in range and on a stride boundary. Whether
 * the slot is live, and at that generation, is the pool's to say. Subtracting
 * first would wrap for the small values a C runtime is most likely to try.
 */
static bool ref_for_handle(uint32_t handle, ObjectPoolRef *ref_out)
{
    uint32_t low = handle & SLOT_MASK;

    if (low < WIN32_HANDLE_BASE) {
        return false;
    }

    uint32_t offset = low - WIN32_HANDLE_BASE;

    if (offset % WIN32_HANDLE_STRIDE != 0) {
        return false;
    }

    ref_out->index = offset / WIN32_HANDLE_STRIDE;
    ref_out->generation = handle >> WIN32_HANDLE_SLOT_BITS;

    return true;
}

void win32_handle_table_init(Win32HandleTable *table)
{
    object_pool_init(&table->pool, table->slots, table->entries, sizeof(table->entries[0]),
                     WIN32_HANDLE_CAPACITY);
}

uint32_t win32_handle_insert(Win32HandleTable *table, win32_handle_type_t type, void *object)
{
    ObjectPoolRef ref;
    Win32HandleEntry *entry = object_pool_alloc(&table->pool, (uint32_t) type, TABLE_OWNER, &ref);

    if (entry == NULL) {
        return WIN32_HANDLE_NONE;
    }

    entry->type = type;
    entry->object = object;

    return handle_for_ref(ref);
}

bool win32_handle_insert_at(Win32HandleTable *table, uint32_t handle, const Win32HandleEntry *entry)
{
    ObjectPoolRef ref;

    if (!ref_for_handle(handle, &ref)) {
        return false;
    }

    Win32HandleEntry *taken =
        object_pool_alloc_at(&table->pool, ref, (uint32_t) entry->type, TABLE_OWNER);

    if (taken == NULL) {
        return false;
    }
    *taken = *entry;

    return true;
}

bool win32_handle_set_inheritable(Win32HandleTable *table, uint32_t handle, bool inheritable)
{
    ObjectPoolRef ref;
    Win32HandleEntry *entry;

    if (!ref_for_handle(handle, &ref) ||
        (entry = object_pool_find(&table->pool, ref, OBJECT_POOL_ANY, OBJECT_POOL_ANY)) == NULL) {
        return false;
    }
    entry->inheritable = inheritable;

    return true;
}

bool win32_handle_set_access(Win32HandleTable *table, uint32_t handle, bool narrowed,
                             uint32_t access)
{
    ObjectPoolRef ref;
    Win32HandleEntry *entry;

    if (!ref_for_handle(handle, &ref) ||
        (entry = object_pool_find(&table->pool, ref, OBJECT_POOL_ANY, OBJECT_POOL_ANY)) == NULL) {
        return false;
    }
    entry->narrowed = narrowed;
    entry->access = access;

    return true;
}

bool win32_handle_set_modeless(Win32HandleTable *table, uint32_t handle, bool modeless)
{
    ObjectPoolRef ref;
    Win32HandleEntry *entry;

    if (!ref_for_handle(handle, &ref) ||
        (entry = object_pool_find(&table->pool, ref, OBJECT_POOL_ANY, OBJECT_POOL_ANY)) == NULL) {
        return false;
    }
    entry->modeless = modeless;

    return true;
}

void win32_handle_table_each(const Win32HandleTable *table,
                             void (*visit)(const Win32HandleEntry *entry, uint32_t value,
                                           void *context),
                             void *context)
{
    for (uint32_t index = 0; index < WIN32_HANDLE_CAPACITY; index++) {
        const ObjectPoolSlot *slot = &table->slots[index];

        if (slot->used) {
            ObjectPoolRef ref = {index, slot->generation};

            visit(&table->entries[index], handle_for_ref(ref), context);
        }
    }
}

const Win32HandleEntry *win32_handle_lookup(const Win32HandleTable *table, uint32_t handle)
{
    ObjectPoolRef ref;

    if (!ref_for_handle(handle, &ref)) {
        return NULL;
    }

    return object_pool_find(&table->pool, ref, OBJECT_POOL_ANY, OBJECT_POOL_ANY);
}

bool win32_handle_remove(Win32HandleTable *table, uint32_t handle)
{
    ObjectPoolRef ref;

    return ref_for_handle(handle, &ref) && object_pool_free(&table->pool, ref);
}

void win32_handle_table_release(Win32HandleTable *table,
                                void (*release)(void *entry, void *context), void *context)
{
    (void) object_pool_release_owner(&table->pool, TABLE_OWNER, release, context);
}
