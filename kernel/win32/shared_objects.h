/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _SHARED_OBJECTS_H_
#define _SHARED_OBJECTS_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "object_pool.h"
#include "phys.h"
#include "wait_queue.h"

/*
 * The objects that belong to the machine rather than to one process: events
 * and file mappings. On Windows 95 any process that knows a name can open the
 * same object, so here too a name is looked up across every process, and an
 * object lives for as long as anything refers to it: a handle in any process,
 * a thread waiting on it, a view of it.
 */

/* Events and mappings across every process, a few each for sixteen. */
#define SHARED_OBJECTS_CAPACITY 128U

/*
 * The terminator included, as the loader's name arguments are: a longer name
 * is refused, not cut (PROVISIONAL: Windows 95's own limit is not measured).
 */
#define SHARED_OBJECT_NAME_SIZE 256U

typedef enum
{
    SharedObjectEvent = 1,
    SharedObjectMapping = 2
} shared_object_type_t;

typedef struct
{
    bool manual_reset;
    bool signalled;
    WaitQueue waiters;
} SharedEvent;

typedef struct
{
    shared_object_type_t type;
    uint32_t references;
    ObjectPoolRef ref;
    char name[SHARED_OBJECT_NAME_SIZE];
    union
    {
        SharedEvent event;
    } as;
} SharedObject;

typedef struct
{
    ObjectPool pool;
    SharedObject *objects;
} SharedObjects;

typedef enum
{
    SharedObjectsOk,
    SharedObjectsFull,
    SharedObjectsNameTooLong,
    SharedObjectsWrongType
} shared_objects_result_t;

/**
 * @brief Make a table over storage the caller provides
 *
 * @param table Table to make
 * @param slots The pool's slots, capacity of them
 * @param objects The objects, capacity of them
 * @param capacity How many objects the table holds
 */
void shared_objects_init(SharedObjects *table, ObjectPoolSlot *slots, SharedObject *objects,
                         uint32_t capacity);

/**
 * @brief Make the machine's table in frames taken at boot
 *
 * Taken once, before any program runs, so nothing a program does grows the
 * kernel's memory.
 *
 * @return false when the frames could not be had
 */
bool shared_objects_boot(PhysAllocator *allocator);

/**
 * @brief The machine's table
 */
SharedObjects *shared_objects_machine(void);

/**
 * @brief Open a named object, or make one, holding a reference to it
 *
 * A name already in use by an object of the same type opens that object,
 * and says so through existed_out; one in use by another type is refused.
 * An empty name makes an object no one else can open.
 *
 * @param table The table
 * @param type What to make, or what a named object must already be
 * @param name NUL-terminated name, at most SHARED_OBJECT_NAME_SIZE - 1 long; "" for none
 * @param[out] object_out Receives the object, with one reference for the caller
 * @param[out] existed_out Receives whether the name was already in use
 * @return SharedObjectsOk, or why nothing was opened
 */
shared_objects_result_t shared_objects_open(SharedObjects *table, shared_object_type_t type,
                                            const char *name, SharedObject **object_out,
                                            bool *existed_out);

/**
 * @brief Find a named object of a type, holding a reference to it
 *
 * @return The object, or NULL when no object of that type has the name
 */
SharedObject *shared_objects_find(SharedObjects *table, shared_object_type_t type,
                                  const char *name);

/**
 * @brief Take one more reference to an object
 */
void shared_objects_hold(SharedObject *object);

/**
 * @brief Give a reference back
 *
 * The last one frees the object and its name. An event's waiters each hold
 * a reference, so none is left on it by then.
 *
 * @return true when that was the last reference
 */
bool shared_objects_release(SharedObjects *table, SharedObject *object);

/**
 * @brief How many objects are alive
 */
uint32_t shared_objects_live(const SharedObjects *table);

#ifdef __cplusplus
}
#endif

#endif /* _SHARED_OBJECTS_H_ */
