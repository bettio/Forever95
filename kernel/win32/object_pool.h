/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _OBJECT_POOL_H_
#define _OBJECT_POOL_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

/*
 * Objects of one size, each slot tagged with a type, an owner and a
 * generation (ADR-066). It is for kernel objects that a program names by
 * handle. The caller owns the arrays a pool starts with, and one that is
 * never told to grow holds what fits in them.
 *
 * A pool told to grow (object_pool_grow_by) takes memory for more objects, a
 * part at a time, once every slot it has is taken, and gives a part back
 * when its last object goes (ADR-810). An object never moves, so a pointer
 * to one is good for as long as the object is.
 *
 * An object is named by its slot and the slot's generation. Freeing it bumps
 * the generation, so a name taken before the free never finds what the slot
 * holds next. A slot whose generation has nowhere left to go is retired
 * rather than reused, so no name can ever come round again. Free slots are
 * reused oldest first, which keeps a slot idle for as long as possible.
 *
 * Allocating and freeing take the same time whatever the pool holds.
 */

/* The last generation a slot can have; freeing it at this one retires it. */
#define OBJECT_POOL_GENERATION_MAX 0xFFFFU

/* Matches every type, or every owner, in object_pool_find. */
#define OBJECT_POOL_ANY 0xFFFFFFFFU

typedef struct
{
    uint32_t index;
    uint32_t generation;
} ObjectPoolRef;

typedef struct
{
    uint32_t type;
    uint32_t owner;
    uint32_t generation;
    uint32_t next_free;
    bool used;
    bool retired;
} ObjectPoolSlot;

/**
 * @brief Where a pool's parts come from (frame_table_room)
 *
 * Gives zeroed storage of at least @p bytes where @p old is NULL; with
 * @p bytes 0 it gives the @p old_bytes at @p old back.
 *
 * @param[out] size_out Receives the storage's own size, which may be more
 * @return The storage, or NULL when there is none
 */
typedef void *(*object_pool_room_fn)(void *old, size_t old_bytes, size_t bytes, size_t *size_out,
                                     void *context);

/* A run of objects past the pool's own arrays, with memory only while it is needed. */
typedef struct
{
    /* The objects, whose size is a multiple of 4, and their slots after them; NULL for none. */
    uint8_t *storage;
    size_t size;
    uint32_t live;
    /* What its slots start at when it has memory again: past every name they had. */
    uint32_t generation;
} ObjectPoolPart;

typedef struct
{
    ObjectPoolSlot *slots;
    uint8_t *storage;
    size_t object_size;
    /* How many objects the two arrays above hold; the parts' come after them. */
    uint32_t first;
    /* One past the last index an object can have. */
    uint32_t capacity;
    /* One past the last index that has memory: a walk goes no further. */
    uint32_t memory_end;
    ObjectPoolPart *parts;
    uint32_t part_objects;
    /* An empty part that keeps its memory, for an object that comes and goes; or none. */
    uint32_t spare;
    object_pool_room_fn room;
    void *room_context;
    uint32_t free_head;
    uint32_t free_tail;
    uint32_t live;
    uint32_t high_water;
    uint32_t retired;
} ObjectPool;

/**
 * @brief Start with every slot free, at generation 0
 *
 * @param slots One per object
 * @param storage capacity objects of object_size bytes each
 */
void object_pool_init(ObjectPool *pool, ObjectPoolSlot *slots, void *storage, size_t object_size,
                      uint32_t capacity);

/**
 * @brief Start with arrays that the pool gets itself, and never gives back
 *
 * @param room Gives them their memory, as it does a part's
 * @return false when there was none
 */
bool object_pool_boot(ObjectPool *pool, size_t object_size, uint32_t capacity,
                      object_pool_room_fn room, void *room_context);

/**
 * @brief Let a pool go past the arrays it was given
 *
 * @param parts One per @p part_objects objects from the arrays' end up to
 *              @p capacity, zeroed
 * @param part_objects How many objects a part holds
 * @param capacity The most objects there can be, those of the arrays included
 * @param room Gives a part its memory and takes it back
 */
void object_pool_grow_by(ObjectPool *pool, ObjectPoolPart *parts, uint32_t part_objects,
                         uint32_t capacity, object_pool_room_fn room, void *room_context);

/**
 * @brief Take the slot that has been free longest
 *
 * The object's bytes are zeroed.
 *
 * @param type What the object is, never OBJECT_POOL_ANY
 * @param owner Who holds it, never OBJECT_POOL_ANY
 * @param[out] ref_out Its name
 * @return The object, or NULL when every slot is taken or retired and the
 *         pool cannot grow
 */
void *object_pool_alloc(ObjectPool *pool, uint32_t type, uint32_t owner, ObjectPoolRef *ref_out);

/**
 * @brief Take one slot by name, at a generation no lower than its own
 *
 * For a name decided elsewhere: a handle a child inherits keeps the value its
 * parent's table gave it. The slot leaves the free list wherever it is in it,
 * and its generation moves up to the name's, never down, so no value this
 * pool issued before can name the object.
 *
 * @param ref The name the object is to have
 * @param type What the object is, never OBJECT_POOL_ANY
 * @param owner Who holds it, never OBJECT_POOL_ANY
 * @return The object, zeroed, or NULL when the slot is out of range, taken,
 *         retired, without memory, or already past the name's generation
 */
void *object_pool_alloc_at(ObjectPool *pool, ObjectPoolRef ref, uint32_t type, uint32_t owner);

/**
 * @brief Find an object by name
 *
 * @param ref As the holder of the name gave it, trusted for nothing
 * @param type The type it must be, or OBJECT_POOL_ANY
 * @param owner The owner it must have, or OBJECT_POOL_ANY
 * @return The object, or NULL for a stale name, a slot out of range, or the
 *         wrong type or owner
 */
void *object_pool_find(const ObjectPool *pool, ObjectPoolRef ref, uint32_t type, uint32_t owner);

/**
 * @brief The next live object of a type, from a cursor that starts at 0
 *
 * @return The object, or NULL after the last
 */
void *object_pool_next(const ObjectPool *pool, uint32_t type, uint32_t *cursor);

/**
 * @brief Give an object's slot back, and end every name it had
 *
 * @return false when the name finds no live object, and nothing changes
 */
bool object_pool_free(ObjectPool *pool, ObjectPoolRef ref);

/**
 * @brief Free every object an owner holds
 *
 * @param release Called with each object before its slot is freed, or NULL
 * @return How many were freed
 */
uint32_t object_pool_release_owner(ObjectPool *pool, uint32_t owner,
                                   void (*release)(void *object, void *context), void *context);

/**
 * @brief How many objects are held now
 */
uint32_t object_pool_live(const ObjectPool *pool);

/**
 * @brief The most objects that were ever held at once
 */
uint32_t object_pool_high_water(const ObjectPool *pool);

/**
 * @brief How many slots will never be used again
 */
uint32_t object_pool_retired(const ObjectPool *pool);

#ifdef __cplusplus
}
#endif

#endif /* _OBJECT_POOL_H_ */
