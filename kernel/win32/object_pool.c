/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "object_pool.h"

#include "libk.h"

#define NO_SLOT 0xFFFFFFFFU
#define NO_PART 0xFFFFFFFFU

static uint32_t part_of(const ObjectPool *pool, uint32_t index)
{
    return (index - pool->first) / pool->part_objects;
}

static uint32_t part_first(const ObjectPool *pool, uint32_t part)
{
    return pool->first + part * pool->part_objects;
}

/* One past a part's last object: the last part may be cut short by the capacity. */
static uint32_t part_end(const ObjectPool *pool, uint32_t part)
{
    uint32_t first = part_first(pool, part);

    return pool->capacity - first < pool->part_objects ? pool->capacity
                                                       : first + pool->part_objects;
}

/* NULL where the index is a part's that has no memory. */
static ObjectPoolSlot *slot_at(const ObjectPool *pool, uint32_t index)
{
    if (index < pool->first) {
        return &pool->slots[index];
    }

    uint32_t number = part_of(pool, index);
    uint8_t *storage = pool->parts[number].storage;

    if (storage == NULL) {
        return NULL;
    }

    ObjectPoolSlot *slots =
        (ObjectPoolSlot *) (void *) (storage + pool->part_objects * pool->object_size);

    return &slots[index - part_first(pool, number)];
}

/* An object whose slot there is. */
static void *object_at(const ObjectPool *pool, uint32_t index)
{
    if (index < pool->first) {
        return pool->storage + (size_t) index * pool->object_size;
    }

    uint32_t number = part_of(pool, index);

    return pool->parts[number].storage +
           (size_t) (index - part_first(pool, number)) * pool->object_size;
}

static void append_free(ObjectPool *pool, uint32_t index)
{
    slot_at(pool, index)->next_free = NO_SLOT;

    if (pool->free_tail == NO_SLOT) {
        pool->free_head = index;
    } else {
        slot_at(pool, pool->free_tail)->next_free = index;
    }

    pool->free_tail = index;
}

static void clear_slot(ObjectPoolSlot *slot, uint32_t generation)
{
    slot->type = 0;
    slot->owner = 0;
    slot->generation = generation;
    slot->used = false;
    slot->retired = false;
}

void object_pool_init(ObjectPool *pool, ObjectPoolSlot *slots, void *storage, size_t object_size,
                      uint32_t capacity)
{
    pool->slots = slots;
    pool->storage = storage;
    pool->object_size = object_size;
    pool->first = capacity;
    pool->capacity = capacity;
    pool->memory_end = capacity;
    pool->parts = NULL;
    pool->part_objects = 0;
    pool->spare = NO_PART;
    pool->room = NULL;
    pool->room_context = NULL;
    pool->free_head = NO_SLOT;
    pool->free_tail = NO_SLOT;
    pool->live = 0;
    pool->high_water = 0;
    pool->retired = 0;

    for (uint32_t index = 0; index < capacity; index++) {
        clear_slot(&slots[index], 0);
        append_free(pool, index);
    }
}

bool object_pool_boot(ObjectPool *pool, size_t object_size, uint32_t capacity,
                      object_pool_room_fn room, void *room_context)
{
    size_t size;
    ObjectPoolSlot *slots = room(NULL, 0, capacity * sizeof(ObjectPoolSlot), &size, room_context);
    void *storage = room(NULL, 0, capacity * object_size, &size, room_context);

    if (slots == NULL || storage == NULL) {
        return false;
    }
    object_pool_init(pool, slots, storage, object_size, capacity);

    return true;
}

void object_pool_grow_by(ObjectPool *pool, ObjectPoolPart *parts, uint32_t part_objects,
                         uint32_t capacity, object_pool_room_fn room, void *room_context)
{
    pool->parts = parts;
    pool->part_objects = part_objects;
    pool->capacity = capacity;
    pool->room = room;
    pool->room_context = room_context;
}

/*
 * Memory for the first part that has none and has names left to give: its
 * slots are free.
 */
static bool grow(ObjectPool *pool)
{
    uint32_t number = 0;

    while (part_first(pool, number) < pool->capacity &&
           (pool->parts[number].storage != NULL ||
            pool->parts[number].generation > OBJECT_POOL_GENERATION_MAX)) {
        number++;
    }
    if (part_first(pool, number) >= pool->capacity) {
        return false;
    }

    ObjectPoolPart *part = &pool->parts[number];
    size_t size = 0;

    part->storage =
        pool->room(NULL, 0, pool->part_objects * (pool->object_size + sizeof(ObjectPoolSlot)),
                   &size, pool->room_context);
    if (part->storage == NULL) {
        return false;
    }
    part->size = size;
    part->live = 0;
    for (uint32_t index = part_first(pool, number); index < part_end(pool, number); index++) {
        clear_slot(slot_at(pool, index), part->generation);
        append_free(pool, index);
    }
    if (part_end(pool, number) > pool->memory_end) {
        pool->memory_end = part_end(pool, number);
    }

    return true;
}

/*
 * An empty part's memory goes back, its slots leaving the free list. A slot
 * that was retired had its last name, so the part has none left either.
 */
static void give_back(ObjectPool *pool, uint32_t number)
{
    ObjectPoolPart *part = &pool->parts[number];
    uint32_t first = part_first(pool, number);
    uint32_t end = part_end(pool, number);
    uint32_t previous = NO_SLOT;
    uint32_t at = pool->free_head;
    size_t size = 0;

    while (at != NO_SLOT) {
        uint32_t next = slot_at(pool, at)->next_free;

        if (at < first || at >= end) {
            previous = at;
        } else {
            if (previous == NO_SLOT) {
                pool->free_head = next;
            } else {
                slot_at(pool, previous)->next_free = next;
            }
            if (pool->free_tail == at) {
                pool->free_tail = previous;
            }
        }
        at = next;
    }

    for (uint32_t index = first; index < end; index++) {
        const ObjectPoolSlot *slot = slot_at(pool, index);
        uint32_t past = slot->generation + (slot->retired ? 1U : 0U);

        if (past > part->generation) {
            part->generation = past;
        }
    }
    (void) pool->room(part->storage, part->size, 0, &size, pool->room_context);
    part->storage = NULL;

    while (pool->memory_end > pool->first && slot_at(pool, pool->memory_end - 1U) == NULL) {
        pool->memory_end = part_first(pool, part_of(pool, pool->memory_end - 1U));
    }
}

static void give_back_spare(ObjectPool *pool)
{
    if (pool->spare != NO_PART) {
        give_back(pool, pool->spare);
        pool->spare = NO_PART;
    }
}

/*
 * An object of a part, or the last of all, has gone. The part that empties
 * last keeps its memory while anything is live: an object made and freed
 * over and over with every other slot taken would have it zeroed each time.
 */
static void settle_parts(ObjectPool *pool, uint32_t index)
{
    if (index >= pool->first) {
        uint32_t number = part_of(pool, index);

        pool->parts[number].live--;
        if (pool->parts[number].live == 0) {
            give_back_spare(pool);
            pool->spare = number;
        }
    }
    if (pool->live == 0) {
        give_back_spare(pool);
    }
}

static void count_taken(ObjectPool *pool, uint32_t index)
{
    pool->live++;
    if (pool->live > pool->high_water) {
        pool->high_water = pool->live;
    }
    if (index >= pool->first) {
        uint32_t number = part_of(pool, index);

        pool->parts[number].live++;
        if (pool->spare == number) {
            pool->spare = NO_PART;
        }
    }
}

void *object_pool_alloc(ObjectPool *pool, uint32_t type, uint32_t owner, ObjectPoolRef *ref_out)
{
    if (pool->free_head == NO_SLOT && !grow(pool)) {
        return NULL;
    }

    uint32_t index = pool->free_head;
    ObjectPoolSlot *slot = slot_at(pool, index);

    pool->free_head = slot->next_free;
    if (pool->free_head == NO_SLOT) {
        pool->free_tail = NO_SLOT;
    }

    slot->type = type;
    slot->owner = owner;
    slot->used = true;
    slot->next_free = NO_SLOT;
    count_taken(pool, index);

    ref_out->index = index;
    ref_out->generation = slot->generation;

    void *object = object_at(pool, index);

    memset(object, 0, pool->object_size);

    return object;
}

/* Unlink a free slot from wherever it is in the list: the list is short, and this is rare. */
static void take_free(ObjectPool *pool, uint32_t index)
{
    uint32_t previous = NO_SLOT;
    uint32_t at = pool->free_head;

    while (at != index) {
        previous = at;
        at = slot_at(pool, at)->next_free;
    }

    uint32_t next = slot_at(pool, index)->next_free;

    if (previous == NO_SLOT) {
        pool->free_head = next;
    } else {
        slot_at(pool, previous)->next_free = next;
    }
    if (pool->free_tail == index) {
        pool->free_tail = previous;
    }
}

void *object_pool_alloc_at(ObjectPool *pool, ObjectPoolRef ref, uint32_t type, uint32_t owner)
{
    if (ref.index >= pool->capacity || ref.generation > OBJECT_POOL_GENERATION_MAX) {
        return NULL;
    }

    ObjectPoolSlot *slot = slot_at(pool, ref.index);

    if (slot == NULL || slot->used || slot->retired || slot->generation > ref.generation) {
        return NULL;
    }

    take_free(pool, ref.index);

    slot->type = type;
    slot->owner = owner;
    slot->generation = ref.generation;
    slot->used = true;
    slot->next_free = NO_SLOT;
    count_taken(pool, ref.index);

    void *object = object_at(pool, ref.index);

    memset(object, 0, pool->object_size);

    return object;
}

static ObjectPoolSlot *live_slot(const ObjectPool *pool, ObjectPoolRef ref)
{
    if (ref.index >= pool->capacity) {
        return NULL;
    }

    ObjectPoolSlot *slot = slot_at(pool, ref.index);

    if (slot == NULL || !slot->used || slot->generation != ref.generation) {
        return NULL;
    }

    return slot;
}

void *object_pool_find(const ObjectPool *pool, ObjectPoolRef ref, uint32_t type, uint32_t owner)
{
    const ObjectPoolSlot *slot = live_slot(pool, ref);

    if (slot == NULL || (type != OBJECT_POOL_ANY && slot->type != type) ||
        (owner != OBJECT_POOL_ANY && slot->owner != owner)) {
        return NULL;
    }

    return object_at(pool, ref.index);
}

/* The next slot in use from @p index on, or NULL, the parts with no memory stepped over. */
static const ObjectPoolSlot *next_used(const ObjectPool *pool, uint32_t *index)
{
    while (*index < pool->memory_end) {
        const ObjectPoolSlot *slot = slot_at(pool, *index);

        if (slot == NULL) {
            *index = part_end(pool, part_of(pool, *index));
        } else if (slot->used) {
            return slot;
        } else {
            (*index)++;
        }
    }

    return NULL;
}

void *object_pool_next(const ObjectPool *pool, uint32_t type, uint32_t *cursor)
{
    const ObjectPoolSlot *slot;

    while ((slot = next_used(pool, cursor)) != NULL) {
        uint32_t index = (*cursor)++;

        if (type == OBJECT_POOL_ANY || slot->type == type) {
            return object_at(pool, index);
        }
    }

    return NULL;
}

bool object_pool_free(ObjectPool *pool, ObjectPoolRef ref)
{
    ObjectPoolSlot *slot = live_slot(pool, ref);

    if (slot == NULL) {
        return false;
    }

    slot->used = false;
    pool->live--;

    if (slot->generation == OBJECT_POOL_GENERATION_MAX) {
        slot->retired = true;
        pool->retired++;
    } else {
        slot->generation++;
        append_free(pool, ref.index);
    }
    settle_parts(pool, ref.index);

    return true;
}

uint32_t object_pool_release_owner(ObjectPool *pool, uint32_t owner,
                                   void (*release)(void *object, void *context), void *context)
{
    uint32_t freed = 0;
    uint32_t index = 0;
    const ObjectPoolSlot *slot;

    while ((slot = next_used(pool, &index)) != NULL) {
        ObjectPoolRef ref = {index++, slot->generation};

        if (slot->owner != owner) {
            continue;
        }
        if (release != NULL) {
            release(object_at(pool, ref.index), context);
        }
        object_pool_free(pool, ref);
        freed++;
    }
    /* An owner's end leaves no memory behind it. */
    give_back_spare(pool);

    return freed;
}

uint32_t object_pool_live(const ObjectPool *pool)
{
    return pool->live;
}

uint32_t object_pool_high_water(const ObjectPool *pool)
{
    return pool->high_water;
}

uint32_t object_pool_retired(const ObjectPool *pool)
{
    return pool->retired;
}
