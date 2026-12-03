/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "global_memory.h"

#include <stddef.h>

#define TABLE_SIZE (GLOBAL_SLOTS_PER_TABLE * GLOBAL_SLOT_SIZE)

static global_error_t from_heap(heap_error_t error)
{
    switch (error) {
    case HeapOk:
        return GlobalOk;
    case HeapNoMemory:
        return GlobalNoMemory;
    case HeapNotInPlace:
        return GlobalNotInPlace;
    case HeapCorrupt:
        return GlobalCorrupt;
    case HeapInvalidBlock:
    default:
        return GlobalInvalidHandle;
    }
}

static bool read_bytes(const GlobalMemory *global, uint32_t address, void *buffer, uint32_t size)
{
    return global->heap.memory.read(global->heap.memory.context, address, buffer, size);
}

static bool write_bytes(const GlobalMemory *global, uint32_t address, const void *buffer,
                        uint32_t size)
{
    return global->heap.memory.write(global->heap.memory.context, address, buffer, size);
}

typedef struct
{
    uint32_t table;
    uint32_t index;
} SlotRef;

typedef enum
{
    SlotFound,
    SlotFreed,
    /* Not shaped as a slot at all: the handle may still be a fixed block's. */
    SlotNone
} slot_lookup_t;

static slot_lookup_t find_slot(const GlobalMemory *global, uint32_t handle, SlotRef *ref_out)
{
    if ((handle & 3U) != GLOBAL_HANDLE_OFFSET) {
        return SlotNone;
    }

    uint32_t slot = handle - GLOBAL_HANDLE_OFFSET;

    for (uint32_t t = 0; t < global->tables_len; t++) {
        uint32_t offset = slot - global->tables[t];

        if (slot < global->tables[t] || offset >= TABLE_SIZE || (offset % GLOBAL_SLOT_SIZE) != 0) {
            continue;
        }
        ref_out->table = t;
        ref_out->index = offset / GLOBAL_SLOT_SIZE;

        return global->used[t][ref_out->index] ? SlotFound : SlotFreed;
    }

    /*
     * Shaped as a moveable handle but in no table: Windows 95 answered it as
     * a freed one, ERROR_INVALID_HANDLE (Q22MEMO handle_local, an edit box's
     * handle), where a bogus value of any other shape is ERROR_INVALID_PARAMETER
     * (Q17BAD glock_bogus).
     */
    return SlotFreed;
}

static uint32_t slot_address(const GlobalMemory *global, SlotRef ref)
{
    return global->tables[ref.table] + ref.index * GLOBAL_SLOT_SIZE;
}

/*
 * The block a slot names, checked: 0 for a discarded one, else a block of
 * the heap whose back pointer still names the slot.
 */
static global_error_t slot_block(GlobalMemory *global, uint32_t handle, uint32_t *pointer_out)
{
    uint32_t pointer;
    uint32_t back;
    uint32_t size;

    if (!read_bytes(global, handle, &pointer, sizeof(pointer))) {
        return GlobalInvalidHandle;
    }
    if (pointer == 0) {
        *pointer_out = 0;
        return GlobalOk;
    }
    if (heap_size(&global->heap, pointer - GLOBAL_BACK_POINTER_SIZE, &size) != HeapOk ||
        size < GLOBAL_BACK_POINTER_SIZE ||
        !read_bytes(global, pointer - GLOBAL_BACK_POINTER_SIZE, &back, sizeof(back)) ||
        back != handle - GLOBAL_HANDLE_OFFSET) {
        return GlobalInvalidHandle;
    }
    *pointer_out = pointer;

    return GlobalOk;
}

static bool read_lock(const GlobalMemory *global, uint32_t handle, uint8_t *lock_out)
{
    return read_bytes(global, handle + GLOBAL_LOCK_OFFSET, lock_out, 1);
}

static bool write_lock(const GlobalMemory *global, uint32_t handle, uint8_t lock)
{
    return write_bytes(global, handle + GLOBAL_LOCK_OFFSET, &lock, 1);
}

static bool write_pointer(const GlobalMemory *global, uint32_t handle, uint32_t pointer)
{
    return write_bytes(global, handle, &pointer, sizeof(pointer));
}

static global_error_t take_slot(GlobalMemory *global, SlotRef *ref_out)
{
    for (uint32_t t = 0; t < global->tables_len; t++) {
        for (uint32_t i = 0; i < GLOBAL_SLOTS_PER_TABLE; i++) {
            if (!global->used[t][i]) {
                global->used[t][i] = true;
                ref_out->table = t;
                ref_out->index = i;
                return GlobalOk;
            }
        }
    }

    if (global->tables_len == GLOBAL_TABLES) {
        return GlobalNoMemory;
    }

    uint32_t table;
    heap_error_t error = heap_alloc(&global->heap, TABLE_SIZE, HEAP_BLOCK_ZERO, &table);
    if (error != HeapOk) {
        return from_heap(error);
    }

    uint32_t t = global->tables_len++;

    global->tables[t] = table;
    for (uint32_t i = 0; i < GLOBAL_SLOTS_PER_TABLE; i++) {
        global->used[t][i] = false;
    }
    global->used[t][0] = true;
    ref_out->table = t;
    ref_out->index = 0;

    return GlobalOk;
}

/* A block for a slot, its back pointer written; the body's address comes back. */
static global_error_t slot_alloc_block(GlobalMemory *global, uint32_t slot, uint32_t size,
                                       uint32_t flags, uint32_t *pointer_out)
{
    uint32_t block;

    if (size > UINT32_MAX - GLOBAL_BACK_POINTER_SIZE) {
        return GlobalNoMemory;
    }

    heap_error_t error =
        heap_alloc(&global->heap, size + GLOBAL_BACK_POINTER_SIZE,
                   (flags & GLOBAL_FLAG_ZEROINIT) != 0 ? HEAP_BLOCK_ZERO : 0, &block);
    if (error != HeapOk) {
        return from_heap(error);
    }
    if (!write_bytes(global, block, &slot, sizeof(slot))) {
        return GlobalCorrupt;
    }
    *pointer_out = block + GLOBAL_BACK_POINTER_SIZE;

    return GlobalOk;
}

bool global_memory_create(GlobalMemory *global, const HeapMemory *memory, uint32_t reserve)
{
    uint32_t base;

    global->tables_len = 0;
    global->ready = heap_create(&global->heap, memory, reserve, HEAP_PAGE_SIZE, &base);

    return global->ready;
}

global_error_t global_alloc(GlobalMemory *global, uint32_t flags, uint32_t size,
                            uint32_t *handle_out)
{
    if ((flags & ~GLOBAL_VALID_FLAGS) != 0) {
        return GlobalBadFlags;
    }

    if ((flags & GLOBAL_FLAG_MOVEABLE) == 0) {
        return from_heap(heap_alloc(&global->heap, size,
                                    (flags & GLOBAL_FLAG_ZEROINIT) != 0 ? HEAP_BLOCK_ZERO : 0,
                                    handle_out));
    }

    SlotRef ref = {0, 0};
    global_error_t error = take_slot(global, &ref);
    if (error != GlobalOk) {
        return error;
    }

    uint32_t slot = slot_address(global, ref);
    uint32_t handle = slot + GLOBAL_HANDLE_OFFSET;
    uint32_t pointer = 0;
    static const uint8_t empty[GLOBAL_SLOT_SIZE];

    if (size > 0) {
        error = slot_alloc_block(global, slot, size, flags, &pointer);
    }
    if (error != GlobalOk || !write_bytes(global, slot, empty, sizeof(empty)) ||
        !write_pointer(global, handle, pointer)) {
        global->used[ref.table][ref.index] = false;
        return error != GlobalOk ? error : GlobalCorrupt;
    }
    *handle_out = handle;

    return GlobalOk;
}

global_error_t global_lock(GlobalMemory *global, uint32_t handle, uint32_t *pointer_out)
{
    SlotRef ref;
    uint32_t size;

    switch (find_slot(global, handle, &ref)) {
    case SlotFreed:
        return GlobalFreedHandle;
    case SlotNone:
        if (heap_size(&global->heap, handle, &size) != HeapOk) {
            return GlobalInvalidHandle;
        }
        *pointer_out = handle;
        return GlobalOk;
    case SlotFound:
    default:
        break;
    }

    uint32_t pointer;
    uint8_t lock;
    global_error_t error = slot_block(global, handle, &pointer);
    if (error != GlobalOk) {
        return error;
    }
    if (pointer != 0) {
        if (!read_lock(global, handle, &lock)) {
            return GlobalInvalidHandle;
        }
        if (lock < GLOBAL_LOCK_MAX && !write_lock(global, handle, (uint8_t) (lock + 1U))) {
            return GlobalInvalidHandle;
        }
    }
    *pointer_out = pointer;

    return GlobalOk;
}

global_error_t global_unlock(GlobalMemory *global, uint32_t handle, bool *locked_out)
{
    SlotRef ref;
    uint32_t size;
    uint8_t lock;

    *locked_out = false;

    switch (find_slot(global, handle, &ref)) {
    case SlotFreed:
        return GlobalFreedHandle;
    case SlotNone:
        return heap_size(&global->heap, handle, &size) == HeapOk ? GlobalOk : GlobalInvalidHandle;
    case SlotFound:
    default:
        break;
    }

    if (!read_lock(global, handle, &lock)) {
        return GlobalInvalidHandle;
    }
    if (lock > 0) {
        lock--;
        if (!write_lock(global, handle, lock)) {
            return GlobalInvalidHandle;
        }
    }
    *locked_out = lock > 0;

    return GlobalOk;
}

global_error_t global_free(GlobalMemory *global, uint32_t handle)
{
    SlotRef ref;

    switch (find_slot(global, handle, &ref)) {
    case SlotFreed:
        return GlobalFreedHandle;
    case SlotNone:
        return from_heap(heap_free(&global->heap, handle));
    case SlotFound:
    default:
        break;
    }

    uint32_t pointer;
    global_error_t error = slot_block(global, handle, &pointer);
    if (error != GlobalOk) {
        return error;
    }
    if (pointer != 0) {
        error = from_heap(heap_free(&global->heap, pointer - GLOBAL_BACK_POINTER_SIZE));
        if (error != GlobalOk) {
            return error;
        }
    }

    static const uint8_t empty[GLOBAL_SLOT_SIZE];

    global->used[ref.table][ref.index] = false;
    (void) write_bytes(global, slot_address(global, ref), empty, sizeof(empty));

    return GlobalOk;
}

global_error_t global_size(GlobalMemory *global, uint32_t handle, uint32_t *size_out)
{
    SlotRef ref;

    switch (find_slot(global, handle, &ref)) {
    case SlotFreed:
        return GlobalFreedHandle;
    case SlotNone:
        return from_heap(heap_size(&global->heap, handle, size_out));
    case SlotFound:
    default:
        break;
    }

    uint32_t pointer;
    uint32_t size;
    global_error_t error = slot_block(global, handle, &pointer);
    if (error != GlobalOk) {
        return error;
    }
    if (pointer == 0) {
        *size_out = 0;
        return GlobalOk;
    }
    if (heap_size(&global->heap, pointer - GLOBAL_BACK_POINTER_SIZE, &size) != HeapOk) {
        return GlobalInvalidHandle;
    }
    *size_out = size - GLOBAL_BACK_POINTER_SIZE;

    return GlobalOk;
}

global_error_t global_flags(GlobalMemory *global, uint32_t handle, uint32_t *flags_out)
{
    SlotRef ref;
    uint32_t size;

    switch (find_slot(global, handle, &ref)) {
    case SlotFreed:
        return GlobalFreedHandle;
    case SlotNone:
        if (heap_size(&global->heap, handle, &size) != HeapOk) {
            return GlobalInvalidHandle;
        }
        *flags_out = 0;
        return GlobalOk;
    case SlotFound:
    default:
        break;
    }

    uint32_t pointer;
    uint8_t lock;
    global_error_t error = slot_block(global, handle, &pointer);
    if (error != GlobalOk) {
        return error;
    }
    if (!read_lock(global, handle, &lock)) {
        return GlobalInvalidHandle;
    }
    *flags_out = lock | (pointer == 0 ? GLOBAL_DISCARDED : 0);

    return GlobalOk;
}

global_error_t global_handle(GlobalMemory *global, uint32_t pointer, uint32_t *handle_out)
{
    SlotRef ref;
    uint32_t back;
    uint32_t size;

    if (heap_contains(&global->heap, pointer) &&
        read_bytes(global, pointer - GLOBAL_BACK_POINTER_SIZE, &back, sizeof(back)) &&
        find_slot(global, back + GLOBAL_HANDLE_OFFSET, &ref) == SlotFound) {
        uint32_t named;

        if (slot_block(global, back + GLOBAL_HANDLE_OFFSET, &named) == GlobalOk &&
            named == pointer) {
            *handle_out = back + GLOBAL_HANDLE_OFFSET;
            return GlobalOk;
        }
    }

    if (heap_size(&global->heap, pointer, &size) != HeapOk) {
        return GlobalInvalidHandle;
    }
    *handle_out = pointer;

    return GlobalOk;
}

global_error_t global_realloc(GlobalMemory *global, uint32_t handle, uint32_t size, uint32_t flags,
                              uint32_t *handle_out)
{
    SlotRef ref;
    uint32_t zero = (flags & GLOBAL_FLAG_ZEROINIT) != 0 ? HEAP_BLOCK_ZERO : 0;

    if ((flags & ~GLOBAL_VALID_FLAGS) != 0) {
        return GlobalBadFlags;
    }

    switch (find_slot(global, handle, &ref)) {
    case SlotFreed:
        return GlobalFreedHandle;
    case SlotNone: {
        uint32_t stay = (flags & GLOBAL_FLAG_MOVEABLE) != 0 ? 0 : HEAP_BLOCK_IN_PLACE;

        if ((flags & GLOBAL_FLAG_MODIFY) != 0) {
            uint32_t ignored;
            global_error_t error = from_heap(heap_size(&global->heap, handle, &ignored));

            *handle_out = handle;
            return error;
        }
        return from_heap(heap_realloc(&global->heap, handle, size, zero | stay, handle_out));
    }
    case SlotFound:
    default:
        break;
    }

    uint32_t pointer;
    global_error_t error = slot_block(global, handle, &pointer);
    if (error != GlobalOk) {
        return error;
    }
    *handle_out = handle;
    if ((flags & GLOBAL_FLAG_MODIFY) != 0) {
        return GlobalOk;
    }

    uint32_t slot = handle - GLOBAL_HANDLE_OFFSET;

    if (pointer == 0) {
        if (size == 0) {
            return GlobalOk;
        }
        error = slot_alloc_block(global, slot, size, flags, &pointer);
        if (error != GlobalOk) {
            return error;
        }
        return write_pointer(global, handle, pointer) ? GlobalOk : GlobalCorrupt;
    }

    uint8_t lock;
    if (!read_lock(global, handle, &lock) || size > UINT32_MAX - GLOBAL_BACK_POINTER_SIZE) {
        return GlobalInvalidHandle;
    }

    uint32_t stay = lock > 0 && (flags & GLOBAL_FLAG_MOVEABLE) == 0 ? HEAP_BLOCK_IN_PLACE : 0;
    uint32_t block;

    error = from_heap(heap_realloc(&global->heap, pointer - GLOBAL_BACK_POINTER_SIZE,
                                   size + GLOBAL_BACK_POINTER_SIZE, zero | stay, &block));
    if (error != GlobalOk) {
        return error;
    }

    return write_pointer(global, handle, block + GLOBAL_BACK_POINTER_SIZE) ? GlobalOk
                                                                           : GlobalCorrupt;
}
