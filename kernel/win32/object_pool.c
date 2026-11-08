/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "object_pool.h"

#include "libk.h"

#define NO_SLOT 0xFFFFFFFFU

static void *object_at(const ObjectPool *pool, uint32_t index)
{
    return pool->storage + (size_t) index * pool->object_size;
}

static void append_free(ObjectPool *pool, uint32_t index)
{
    pool->slots[index].next_free = NO_SLOT;

    if (pool->free_tail == NO_SLOT) {
        pool->free_head = index;
    } else {
        pool->slots[pool->free_tail].next_free = index;
    }

    pool->free_tail = index;
}

void object_pool_init(ObjectPool *pool, ObjectPoolSlot *slots, void *storage, size_t object_size,
                      uint32_t capacity)
{
    pool->slots = slots;
    pool->storage = storage;
    pool->object_size = object_size;
    pool->capacity = capacity;
    pool->free_head = NO_SLOT;
    pool->free_tail = NO_SLOT;
    pool->live = 0;
    pool->high_water = 0;
    pool->retired = 0;

    for (uint32_t index = 0; index < capacity; index++) {
        ObjectPoolSlot *slot = &slots[index];

        slot->type = 0;
        slot->owner = 0;
        slot->generation = 0;
        slot->used = false;
        slot->retired = false;
        append_free(pool, index);
    }
}

void *object_pool_alloc(ObjectPool *pool, uint32_t type, uint32_t owner, ObjectPoolRef *ref_out)
{
    uint32_t index = pool->free_head;

    if (index == NO_SLOT) {
        return NULL;
    }

    ObjectPoolSlot *slot = &pool->slots[index];

    pool->free_head = slot->next_free;
    if (pool->free_head == NO_SLOT) {
        pool->free_tail = NO_SLOT;
    }

    slot->type = type;
    slot->owner = owner;
    slot->used = true;
    slot->next_free = NO_SLOT;

    pool->live++;
    if (pool->live > pool->high_water) {
        pool->high_water = pool->live;
    }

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
        at = pool->slots[at].next_free;
    }

    uint32_t next = pool->slots[index].next_free;

    if (previous == NO_SLOT) {
        pool->free_head = next;
    } else {
        pool->slots[previous].next_free = next;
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

    ObjectPoolSlot *slot = &pool->slots[ref.index];

    if (slot->used || slot->retired || slot->generation > ref.generation) {
        return NULL;
    }

    take_free(pool, ref.index);

    slot->type = type;
    slot->owner = owner;
    slot->generation = ref.generation;
    slot->used = true;
    slot->next_free = NO_SLOT;

    pool->live++;
    if (pool->live > pool->high_water) {
        pool->high_water = pool->live;
    }

    void *object = object_at(pool, ref.index);

    memset(object, 0, pool->object_size);

    return object;
}

static ObjectPoolSlot *live_slot(const ObjectPool *pool, ObjectPoolRef ref)
{
    if (ref.index >= pool->capacity) {
        return NULL;
    }

    ObjectPoolSlot *slot = &pool->slots[ref.index];

    if (!slot->used || slot->generation != ref.generation) {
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
        return true;
    }

    slot->generation++;
    append_free(pool, ref.index);

    return true;
}

uint32_t object_pool_release_owner(ObjectPool *pool, uint32_t owner,
                                   void (*release)(void *object, void *context), void *context)
{
    uint32_t freed = 0;

    for (uint32_t index = 0; index < pool->capacity; index++) {
        ObjectPoolSlot *slot = &pool->slots[index];

        if (!slot->used || slot->owner != owner) {
            continue;
        }

        if (release != NULL) {
            release(object_at(pool, index), context);
        }

        ObjectPoolRef ref = {index, slot->generation};

        object_pool_free(pool, ref);
        freed++;
    }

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
