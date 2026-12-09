/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "w16_local.h"

#include <stddef.h>

/* An arena's words: every arena has the first two, a free one (and a sentinel) the rest. */
#define ARENA_PREV 0U
#define ARENA_NEXT 2U
#define ARENA_SIZE 4U
#define ARENA_FREE_PREV 6U
#define ARENA_FREE_NEXT 8U
/* In an arena's own previous-arena word: it is busy, and it holds a moveable block. */
#define ARENA_BUSY 0x0001U
#define ARENA_MOVEABLE 0x0002U
#define ARENA_FLAGS 0x0003U

#define FIXED_HEADER 4U
#define MOVEABLE_HEADER 6U
#define SENTINEL_SIZE 10U
/* The least a free arena can be: its five words, rounded to the arenas' alignment. */
#define FREE_MINIMUM 12U
#define ALIGNMENT 4U

/* The information block, a busy block of its own right after the first sentinel. */
#define INFO_SIZE 0x2CU
#define INFO_ITEMS 0x04U
#define INFO_FIRST 0x06U
#define INFO_LAST 0x0AU
#define INFO_HTABLE 0x14U
#define INFO_HFREE 0x16U
#define INFO_HDELTA 0x18U
#define INFO_EXTRA 0x24U
#define INFO_MINSIZE 0x26U
#define INFO_MAGIC 0x28U
#define HEAP_MAGIC 0x484CU
#define HANDLE_DELTA 0x20U
#define EXTRA_BYTES 0x0200U

/* A handle table: its count, its entries (address, flags, lock count), then the next table. */
#define ENTRY_SIZE 4U
#define ENTRY_ADDRESS 0U
#define ENTRY_FLAGS 2U
#define ENTRY_LOCKS 3U
#define ENTRY_FREE 0xFFU
#define ENTRY_DISCARDED 0x40U

typedef struct
{
    Vm *vm;
    uint16_t selector;
    uint16_t info;
} Heap;

static uint16_t word_at(const Heap *heap, uint16_t offset)
{
    uint16_t value = 0;

    (void) cpu_read16(heap->vm, heap->selector, offset, &value);

    return value;
}

static void put_word(const Heap *heap, uint16_t offset, uint16_t value)
{
    (void) cpu_write16(heap->vm, heap->selector, offset, value);
}

static uint8_t byte_at(const Heap *heap, uint16_t offset)
{
    uint8_t value = 0;

    (void) cpu_read(heap->vm, heap->selector, offset, &value, 1);

    return value;
}

static void put_byte(const Heap *heap, uint16_t offset, uint8_t value)
{
    (void) cpu_write(heap->vm, heap->selector, offset, &value, 1);
}

static void zero(const Heap *heap, uint16_t offset, uint16_t size)
{
    for (uint16_t at = 0; at < size; at++) {
        put_byte(heap, (uint16_t) (offset + at), 0);
    }
}

static uint16_t aligned(uint16_t value)
{
    return (uint16_t) ((value + ALIGNMENT - 1U) & ~(ALIGNMENT - 1U));
}

/* The heap @p selector's segment names at its word 6; false when it has none. */
static bool heap_of(Vm *vm, uint16_t selector, Heap *heap)
{
    heap->vm = vm;
    heap->selector = selector;
    heap->info = word_at(heap, W16_LOCAL_HEAP_WORD);

    return heap->info != 0 && word_at(heap, (uint16_t) (heap->info + INFO_MAGIC)) == HEAP_MAGIC;
}

static uint16_t next_of(const Heap *heap, uint16_t arena)
{
    return word_at(heap, (uint16_t) (arena + ARENA_NEXT));
}

static uint16_t prev_of(const Heap *heap, uint16_t arena)
{
    return (uint16_t) (word_at(heap, (uint16_t) (arena + ARENA_PREV)) & ~ARENA_FLAGS);
}

static uint16_t flags_of(const Heap *heap, uint16_t arena)
{
    return (uint16_t) (word_at(heap, (uint16_t) (arena + ARENA_PREV)) & ARENA_FLAGS);
}

static void set_prev(const Heap *heap, uint16_t arena, uint16_t prev, uint16_t flags)
{
    put_word(heap, (uint16_t) (arena + ARENA_PREV), (uint16_t) (prev | flags));
}

static void add_items(const Heap *heap, int delta)
{
    uint16_t at = (uint16_t) (heap->info + INFO_ITEMS);

    put_word(heap, at, (uint16_t) (word_at(heap, at) + delta));
}

/* A free arena's place in the free list, between @p before and @p after. */
static void link_free(const Heap *heap, uint16_t arena, uint16_t before, uint16_t after)
{
    put_word(heap, (uint16_t) (arena + ARENA_FREE_PREV), before);
    put_word(heap, (uint16_t) (arena + ARENA_FREE_NEXT), after);
    put_word(heap, (uint16_t) (before + ARENA_FREE_NEXT), arena);
    put_word(heap, (uint16_t) (after + ARENA_FREE_PREV), arena);
}

static void unlink_free(const Heap *heap, uint16_t arena)
{
    uint16_t before = word_at(heap, (uint16_t) (arena + ARENA_FREE_PREV));
    uint16_t after = word_at(heap, (uint16_t) (arena + ARENA_FREE_NEXT));

    put_word(heap, (uint16_t) (before + ARENA_FREE_NEXT), after);
    put_word(heap, (uint16_t) (after + ARENA_FREE_PREV), before);
}

/* The free arena before @p arena in the free list's address order, the first sentinel at least. */
static uint16_t free_before(const Heap *heap, uint16_t arena)
{
    uint16_t first = word_at(heap, (uint16_t) (heap->info + INFO_FIRST));
    uint16_t at = first;

    for (;;) {
        uint16_t following = word_at(heap, (uint16_t) (at + ARENA_FREE_NEXT));

        if (following >= arena || following == at) {
            return at;
        }
        at = following;
    }
}

/* Marks @p arena free, its size its room, and joins it to the list and to free neighbours. */
static void release(const Heap *heap, uint16_t arena)
{
    uint16_t prev = prev_of(heap, arena);
    uint16_t next = next_of(heap, arena);
    uint16_t before = free_before(heap, arena);

    set_prev(heap, arena, prev, 0);
    put_word(heap, (uint16_t) (arena + ARENA_SIZE), (uint16_t) (next - arena));
    link_free(heap, arena, before, word_at(heap, (uint16_t) (before + ARENA_FREE_NEXT)));
    if ((flags_of(heap, next) & ARENA_BUSY) == 0) {
        uint16_t after = next_of(heap, next);

        unlink_free(heap, next);
        put_word(heap, (uint16_t) (arena + ARENA_NEXT), after);
        set_prev(heap, after, arena, flags_of(heap, after));
        put_word(heap, (uint16_t) (arena + ARENA_SIZE), (uint16_t) (after - arena));
        add_items(heap, -1);
        next = after;
    }
    if ((flags_of(heap, prev) & ARENA_BUSY) == 0) {
        unlink_free(heap, arena);
        put_word(heap, (uint16_t) (prev + ARENA_NEXT), next);
        set_prev(heap, next, prev, flags_of(heap, next));
        put_word(heap, (uint16_t) (prev + ARENA_SIZE), (uint16_t) (next - prev));
        add_items(heap, -1);
    }
}

/*
 * A busy arena of @p total bytes carved from the free arena @p arena: at its
 * start for a fixed block, at its end for a moveable one, the rest left free
 * when it can hold a free arena.
 */
static uint16_t carve(const Heap *heap, uint16_t arena, uint16_t total, uint16_t busy)
{
    uint16_t room = (uint16_t) (next_of(heap, arena) - arena);
    uint16_t next = next_of(heap, arena);
    uint16_t prev = prev_of(heap, arena);

    if ((uint16_t) (room - total) < FREE_MINIMUM) {
        unlink_free(heap, arena);
        set_prev(heap, arena, prev, busy);
        return arena;
    }
    add_items(heap, 1);
    if ((busy & ARENA_MOVEABLE) == 0) {
        uint16_t rest = (uint16_t) (arena + total);
        uint16_t before = word_at(heap, (uint16_t) (arena + ARENA_FREE_PREV));
        uint16_t after = word_at(heap, (uint16_t) (arena + ARENA_FREE_NEXT));

        /*
         * A fixed block's first words hold the free arena's size and the free
         * list's links, as W1's dump shows: the arena is made smaller first,
         * and marked busy after.
         */
        put_word(heap, (uint16_t) (arena + ARENA_SIZE), total);
        put_word(heap, (uint16_t) (arena + ARENA_FREE_NEXT), rest);
        set_prev(heap, rest, arena, 0);
        put_word(heap, (uint16_t) (rest + ARENA_NEXT), next);
        put_word(heap, (uint16_t) (rest + ARENA_SIZE), (uint16_t) (next - rest));
        link_free(heap, rest, before, after);
        set_prev(heap, next, rest, flags_of(heap, next));
        set_prev(heap, arena, prev, busy);
        put_word(heap, (uint16_t) (arena + ARENA_NEXT), rest);
        return arena;
    }

    uint16_t block = (uint16_t) (next - total);

    set_prev(heap, block, arena, busy);
    put_word(heap, (uint16_t) (block + ARENA_NEXT), next);
    set_prev(heap, next, block, flags_of(heap, next));
    put_word(heap, (uint16_t) (arena + ARENA_NEXT), block);
    put_word(heap, (uint16_t) (arena + ARENA_SIZE), (uint16_t) (block - arena));

    return block;
}

/* The first free arena that holds @p total bytes: from the bottom, or for a moveable block from the
 * top. */
static uint16_t find_free(const Heap *heap, uint16_t total, bool from_top)
{
    uint16_t first = word_at(heap, (uint16_t) (heap->info + INFO_FIRST));
    uint16_t last = word_at(heap, (uint16_t) (heap->info + INFO_LAST));
    uint16_t at = word_at(heap, (uint16_t) ((from_top ? last : first) +
                                            (from_top ? ARENA_FREE_PREV : ARENA_FREE_NEXT)));

    while (at != first && at != last) {
        if ((uint16_t) (next_of(heap, at) - at) >= total) {
            return at;
        }
        at = word_at(heap, (uint16_t) (at + (from_top ? ARENA_FREE_PREV : ARENA_FREE_NEXT)));
    }

    return 0;
}

static uint16_t block_total(uint16_t header, uint16_t size)
{
    return aligned((uint16_t) (header + size));
}

/* A fixed block of @p size bytes; its arena, or 0. */
static uint16_t take_fixed(const Heap *heap, uint16_t size)
{
    uint16_t total = block_total(FIXED_HEADER, size);
    uint16_t arena = find_free(heap, total, false);

    return arena != 0 ? carve(heap, arena, total, ARENA_BUSY) : 0;
}

/* A handle entry off the free list, a new table made when there is none; 0 when none can be. */
static uint16_t take_entry(const Heap *heap)
{
    uint16_t entry = word_at(heap, (uint16_t) (heap->info + INFO_HFREE));

    if (entry == 0) {
        uint16_t count = word_at(heap, (uint16_t) (heap->info + INFO_HDELTA));
        uint16_t arena = take_fixed(heap, (uint16_t) (2U + ENTRY_SIZE * count + 2U));

        if (arena == 0) {
            return 0;
        }

        uint16_t table = (uint16_t) (arena + FIXED_HEADER);
        uint16_t link = word_at(heap, (uint16_t) (heap->info + INFO_HTABLE));

        put_word(heap, table, count);
        for (uint16_t at = 0; at < count; at++) {
            uint16_t here = (uint16_t) (table + 2U + ENTRY_SIZE * at);

            put_word(heap, (uint16_t) (here + ENTRY_ADDRESS),
                     at + 1U < count ? (uint16_t) (here + ENTRY_SIZE) : 0);
            put_byte(heap, (uint16_t) (here + ENTRY_FLAGS), ENTRY_FREE);
            put_byte(heap, (uint16_t) (here + ENTRY_LOCKS), ENTRY_FREE);
        }
        /* A table chains to the one made before it. */
        put_word(heap, (uint16_t) (table + 2U + ENTRY_SIZE * count), link);
        put_word(heap, (uint16_t) (heap->info + INFO_HTABLE), table);
        entry = (uint16_t) (table + 2U);
    }
    put_word(heap, (uint16_t) (heap->info + INFO_HFREE),
             word_at(heap, (uint16_t) (entry + ENTRY_ADDRESS)));
    put_word(heap, (uint16_t) (entry + ENTRY_ADDRESS), 0);
    put_byte(heap, (uint16_t) (entry + ENTRY_FLAGS), 0);
    put_byte(heap, (uint16_t) (entry + ENTRY_LOCKS), 0);

    return entry;
}

static void give_entry(const Heap *heap, uint16_t entry)
{
    put_word(heap, (uint16_t) (entry + ENTRY_ADDRESS),
             word_at(heap, (uint16_t) (heap->info + INFO_HFREE)));
    put_byte(heap, (uint16_t) (entry + ENTRY_FLAGS), ENTRY_FREE);
    put_byte(heap, (uint16_t) (entry + ENTRY_LOCKS), ENTRY_FREE);
    put_word(heap, (uint16_t) (heap->info + INFO_HFREE), entry);
}

/* A moveable block's data for @p entry, from the top; its address, or 0. */
static uint16_t take_moveable(const Heap *heap, uint16_t entry, uint16_t size)
{
    uint16_t total = block_total(MOVEABLE_HEADER, size);
    uint16_t arena = find_free(heap, total, true);

    if (arena == 0) {
        return 0;
    }

    uint16_t block = carve(heap, arena, total, ARENA_BUSY | ARENA_MOVEABLE);

    put_word(heap, (uint16_t) (block + FIXED_HEADER), entry);

    return (uint16_t) (block + MOVEABLE_HEADER);
}

static bool is_moveable(uint16_t handle)
{
    return (handle & 2U) != 0;
}

bool w16_local_init(Vm *vm, uint16_t selector, uint16_t start, uint16_t end)
{
    Heap heap = {vm, selector, 0};
    uint16_t first = aligned(start);
    uint16_t info_arena = aligned((uint16_t) (first + SENTINEL_SIZE));
    uint16_t info = (uint16_t) (info_arena + FIXED_HEADER);
    uint16_t free_arena = (uint16_t) (info + INFO_SIZE);
    uint16_t last = (uint16_t) ((end + 1U - SENTINEL_SIZE - 2U) & ~(ALIGNMENT - 1U));

    if (end <= start || last < free_arena + FREE_MINIMUM) {
        return false;
    }
    zero(&heap, info, INFO_SIZE);
    set_prev(&heap, first, first, ARENA_BUSY);
    put_word(&heap, (uint16_t) (first + ARENA_NEXT), info_arena);
    put_word(&heap, (uint16_t) (first + ARENA_SIZE), SENTINEL_SIZE);
    put_word(&heap, (uint16_t) (first + ARENA_FREE_PREV), first);
    put_word(&heap, (uint16_t) (first + ARENA_FREE_NEXT), free_arena);
    set_prev(&heap, info_arena, first, ARENA_BUSY);
    put_word(&heap, (uint16_t) (info_arena + ARENA_NEXT), free_arena);
    set_prev(&heap, free_arena, info_arena, 0);
    put_word(&heap, (uint16_t) (free_arena + ARENA_NEXT), last);
    put_word(&heap, (uint16_t) (free_arena + ARENA_SIZE), (uint16_t) (last - free_arena));
    put_word(&heap, (uint16_t) (free_arena + ARENA_FREE_PREV), first);
    put_word(&heap, (uint16_t) (free_arena + ARENA_FREE_NEXT), last);
    set_prev(&heap, last, free_arena, ARENA_BUSY);
    put_word(&heap, (uint16_t) (last + ARENA_NEXT), last);
    put_word(&heap, (uint16_t) (last + ARENA_SIZE), SENTINEL_SIZE);
    put_word(&heap, (uint16_t) (last + ARENA_FREE_PREV), free_arena);
    put_word(&heap, (uint16_t) (last + ARENA_FREE_NEXT), last);

    put_word(&heap, (uint16_t) (info + INFO_ITEMS), 4);
    put_word(&heap, (uint16_t) (info + INFO_FIRST), first);
    put_word(&heap, (uint16_t) (info + INFO_LAST), last);
    put_word(&heap, (uint16_t) (info + INFO_HDELTA), HANDLE_DELTA);
    put_word(&heap, (uint16_t) (info + INFO_EXTRA), EXTRA_BYTES);
    put_word(&heap, (uint16_t) (info + INFO_MINSIZE), (uint16_t) (end - start - 1U));
    put_word(&heap, (uint16_t) (info + INFO_MAGIC), HEAP_MAGIC);
    put_word(&heap, W16_LOCAL_HEAP_WORD, info);

    return true;
}

uint16_t w16_local_alloc(Vm *vm, uint16_t selector, uint16_t flags, uint16_t size)
{
    Heap heap;

    if (!heap_of(vm, selector, &heap)) {
        return 0;
    }
    if ((flags & W16_LMEM_MOVEABLE) == 0) {
        uint16_t arena = size != 0 ? take_fixed(&heap, size) : 0;

        if (arena == 0) {
            return 0;
        }
        if ((flags & W16_LMEM_ZEROINIT) != 0) {
            zero(&heap, (uint16_t) (arena + FIXED_HEADER), size);
        }
        return (uint16_t) (arena + FIXED_HEADER);
    }

    uint16_t entry = take_entry(&heap);

    if (entry == 0) {
        return 0;
    }
    if (size == 0) {
        put_byte(&heap, (uint16_t) (entry + ENTRY_FLAGS), ENTRY_DISCARDED);
        return entry;
    }

    uint16_t data = take_moveable(&heap, entry, size);

    if (data == 0) {
        give_entry(&heap, entry);
        return 0;
    }
    if ((flags & W16_LMEM_ZEROINIT) != 0) {
        zero(&heap, data, size);
    }
    put_word(&heap, (uint16_t) (entry + ENTRY_ADDRESS), data);
    put_byte(&heap, (uint16_t) (entry + ENTRY_FLAGS),
             (uint8_t) ((flags & W16_LMEM_DISCARDABLE) >> 8));

    return entry;
}

/* The arena a block's data lies in. */
static uint16_t arena_of(uint16_t data, bool moveable)
{
    return (uint16_t) (data - (moveable ? MOVEABLE_HEADER : FIXED_HEADER));
}

static uint16_t room_of(const Heap *heap, uint16_t data, bool moveable)
{
    uint16_t arena = arena_of(data, moveable);

    return (uint16_t) (next_of(heap, arena) - arena - (moveable ? MOVEABLE_HEADER : FIXED_HEADER));
}

static void copy_within(const Heap *heap, uint16_t to, uint16_t from, uint16_t size)
{
    for (uint16_t at = 0; at < size; at++) {
        put_byte(heap, (uint16_t) (to + at), byte_at(heap, (uint16_t) (from + at)));
    }
}

uint16_t w16_local_realloc(Vm *vm, uint16_t selector, uint16_t handle, uint16_t size,
                           uint16_t flags)
{
    Heap heap;

    if (!heap_of(vm, selector, &heap) || (flags & W16_LMEM_MODIFY) != 0) {
        return heap.info != 0 && (flags & W16_LMEM_MODIFY) != 0 ? handle : 0;
    }
    if (!is_moveable(handle)) {
        uint16_t room = room_of(&heap, handle, false);

        if (size <= room) {
            return handle;
        }
        if ((flags & W16_LMEM_MOVEABLE) == 0) {
            return 0;
        }

        uint16_t arena = take_fixed(&heap, size);

        if (arena == 0) {
            return 0;
        }
        copy_within(&heap, (uint16_t) (arena + FIXED_HEADER), handle, room);
        release(&heap, arena_of(handle, false));
        return (uint16_t) (arena + FIXED_HEADER);
    }

    uint16_t old = word_at(&heap, (uint16_t) (handle + ENTRY_ADDRESS));
    uint16_t room = old != 0 ? room_of(&heap, old, true) : 0;

    if (size == 0) {
        return 0;
    }
    if (old != 0 && block_total(MOVEABLE_HEADER, size) <= room + MOVEABLE_HEADER) {
        return handle;
    }

    uint16_t data = take_moveable(&heap, handle, size);

    if (data == 0) {
        return 0;
    }
    if (old != 0) {
        copy_within(&heap, data, old, room < size ? room : size);
        release(&heap, arena_of(old, true));
    }
    put_word(&heap, (uint16_t) (handle + ENTRY_ADDRESS), data);
    put_byte(&heap, (uint16_t) (handle + ENTRY_FLAGS),
             (uint8_t) (byte_at(&heap, (uint16_t) (handle + ENTRY_FLAGS)) & ~ENTRY_DISCARDED));

    return handle;
}

uint16_t w16_local_free(Vm *vm, uint16_t selector, uint16_t handle)
{
    Heap heap;

    if (handle == 0) {
        return 0;
    }
    if (!heap_of(vm, selector, &heap)) {
        return handle;
    }
    if (!is_moveable(handle)) {
        release(&heap, arena_of(handle, false));
        return 0;
    }

    uint16_t data = word_at(&heap, (uint16_t) (handle + ENTRY_ADDRESS));

    if (data != 0) {
        release(&heap, arena_of(data, true));
    }
    give_entry(&heap, handle);

    return 0;
}

uint16_t w16_local_lock(Vm *vm, uint16_t selector, uint16_t handle)
{
    Heap heap;

    if (!heap_of(vm, selector, &heap) || !is_moveable(handle)) {
        return handle;
    }

    uint16_t data = word_at(&heap, (uint16_t) (handle + ENTRY_ADDRESS));
    uint8_t locks = byte_at(&heap, (uint16_t) (handle + ENTRY_LOCKS));

    if (data != 0 && locks != ENTRY_FREE) {
        put_byte(&heap, (uint16_t) (handle + ENTRY_LOCKS), (uint8_t) (locks + 1U));
    }

    return data;
}

bool w16_local_unlock(Vm *vm, uint16_t selector, uint16_t handle)
{
    Heap heap;

    if (!heap_of(vm, selector, &heap) || !is_moveable(handle)) {
        return false;
    }

    uint8_t locks = byte_at(&heap, (uint16_t) (handle + ENTRY_LOCKS));

    if (locks == 0 || locks == ENTRY_FREE) {
        return false;
    }
    locks--;
    put_byte(&heap, (uint16_t) (handle + ENTRY_LOCKS), locks);

    return locks != 0;
}

uint16_t w16_local_size(Vm *vm, uint16_t selector, uint16_t handle)
{
    Heap heap;

    if (handle == 0 || !heap_of(vm, selector, &heap)) {
        return 0;
    }
    if (!is_moveable(handle)) {
        return room_of(&heap, handle, false);
    }

    uint16_t data = word_at(&heap, (uint16_t) (handle + ENTRY_ADDRESS));

    return data != 0 ? room_of(&heap, data, true) : 0;
}

uint16_t w16_local_flags(Vm *vm, uint16_t selector, uint16_t handle)
{
    Heap heap;

    if (!heap_of(vm, selector, &heap) || !is_moveable(handle)) {
        return 0;
    }

    return (uint16_t) ((byte_at(&heap, (uint16_t) (handle + ENTRY_FLAGS)) << 8) |
                       byte_at(&heap, (uint16_t) (handle + ENTRY_LOCKS)));
}

uint16_t w16_local_handle(Vm *vm, uint16_t selector, uint16_t address)
{
    Heap heap;

    if (!heap_of(vm, selector, &heap) || (address & 2U) == 0) {
        return address;
    }

    return word_at(&heap, (uint16_t) (address - 2U));
}

uint16_t w16_local_largest(Vm *vm, uint16_t selector)
{
    Heap heap;
    uint16_t largest = 0;

    if (!heap_of(vm, selector, &heap)) {
        return 0;
    }

    uint16_t first = word_at(&heap, (uint16_t) (heap.info + INFO_FIRST));
    uint16_t last = word_at(&heap, (uint16_t) (heap.info + INFO_LAST));

    for (uint16_t at = word_at(&heap, (uint16_t) (first + ARENA_FREE_NEXT));
         at != last && at != first; at = word_at(&heap, (uint16_t) (at + ARENA_FREE_NEXT))) {
        uint16_t room = (uint16_t) (next_of(&heap, at) - at - FIXED_HEADER);

        if (room > largest) {
            largest = room;
        }
    }

    return largest;
}
