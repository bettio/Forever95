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

#include "file_path.h"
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

/*
 * Events, mutexes, semaphores and mappings across every process. Run 11's
 * Q98WAIT2 holds 130 events at once, 65 in each of two processes, as a wait
 * on many objects invites; Windows 95's own bound is far above it.
 */
#define SHARED_OBJECTS_CAPACITY 512U

/*
 * The terminator included, as the loader's name arguments are: a longer name
 * is refused, not cut (PROVISIONAL: Windows 95's own limit is not measured).
 */
#define SHARED_OBJECT_NAME_SIZE 256U

typedef enum
{
    SharedObjectEvent = 1,
    SharedObjectMapping = 2,
    SharedObjectMutex = 3,
    SharedObjectSemaphore = 4,
    /* A watch FindFirstChangeNotificationA made, which no name finds (ADR-224). */
    SharedObjectChange = 5
} shared_object_type_t;

typedef struct
{
    bool manual_reset;
    bool signalled;
    WaitQueue waiters;
} SharedEvent;

/*
 * A mutex: the thread that owns it, by TID (never reused in a boot), and how
 * many waits it has taken it by; 0 owns nothing.
 */
typedef struct
{
    uint32_t owner;
    uint32_t recursion;
    WaitQueue waiters;
} SharedMutex;

typedef struct
{
    int32_t count;
    int32_t maximum;
    WaitQueue waiters;
} SharedSemaphore;

/*
 * A folder watched for changes: the folder by its long names in capitals,
 * the FILE_NOTIFY_CHANGE_ bits and whether below it too, and how many
 * changes it holds, which is what signals it.
 */
typedef struct
{
    uint32_t filter;
    bool subtree;
    uint32_t pending;
    WaitQueue waiters;
    char folder[FILE_PATH_MAX];
} SharedChange;

struct FileObject;

/*
 * A file mapping: its pages, made once, at one place in the shared window,
 * and for a mapping of a file the open it holds (ADR-201).
 */
typedef struct
{
    uint32_t base;
    uint32_t size;
    uint32_t pages;
    /* Its PAGE_ protection, as CreateFileMappingA was asked. */
    uint32_t protection;
    /* A PAGE_WRITECOPY mapping a FILE_MAP_COPY view has written through. */
    bool copied;
    /* The file whose bytes it has, or NULL for memory alone. */
    struct FileObject *file;
} SharedMapping;

typedef struct SharedObject
{
    shared_object_type_t type;
    uint32_t references;
    ObjectPoolRef ref;
    char name[SHARED_OBJECT_NAME_SIZE];
    union
    {
        SharedEvent event;
        SharedMapping mapping;
        SharedMutex mutex;
        SharedSemaphore semaphore;
        SharedChange change;
    } as;
} SharedObject;

/* What an object's last reference sets going, before its slot is freed: a mapping's memory. */
typedef void (*shared_object_teardown_t)(SharedObject *object);

typedef struct
{
    ObjectPool pool;
    SharedObject *objects;
    shared_object_teardown_t teardown;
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
 * @param teardown Called with each object whose last reference goes, or NULL
 */
void shared_objects_init(SharedObjects *table, ObjectPoolSlot *slots, SharedObject *objects,
                         uint32_t capacity, shared_object_teardown_t teardown);

/**
 * @brief Make the machine's table in frames taken at boot
 *
 * Taken once, before any program runs, so nothing a program does grows the
 * kernel's memory.
 *
 * @param teardown As shared_objects_init's
 * @return false when the frames could not be had
 */
bool shared_objects_boot(PhysAllocator *allocator, shared_object_teardown_t teardown);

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
 * @brief Whether an object of any type has the name
 */
bool shared_objects_named(SharedObjects *table, const char *name);

/**
 * @brief Take one more reference to an object
 */
void shared_objects_hold(SharedObject *object);

/**
 * @brief Give a reference back
 *
 * The last one tears the object down, then frees it and its name. An
 * event's waiters each hold a reference, so none is left on it by then.
 *
 * @return true when that was the last reference
 */
bool shared_objects_release(SharedObjects *table, SharedObject *object);

/**
 * @brief How many objects are alive
 */
uint32_t shared_objects_live(const SharedObjects *table);

/**
 * @brief The next live object of a type, in the table's own order
 *
 * @param after The object to go on from, or NULL for the first
 * @return That object, or NULL when there is none further
 */
SharedObject *shared_objects_next(SharedObjects *table, shared_object_type_t type,
                                  const SharedObject *after);

#ifdef __cplusplus
}
#endif

#endif /* _SHARED_OBJECTS_H_ */
