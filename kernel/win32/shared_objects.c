/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "shared_objects.h"

#include "libk.h"
#include "physmap.h"

/* Every object has the one owner: the machine, not the process that made it. */
#define MACHINE_OWNER 0U

static SharedObjects machine;

void shared_objects_init(SharedObjects *table, ObjectPoolSlot *slots, SharedObject *objects,
                         uint32_t capacity, shared_object_teardown_t teardown)
{
    memset(objects, 0, capacity * sizeof(objects[0]));
    object_pool_init(&table->pool, slots, objects, sizeof(objects[0]), capacity);
    table->objects = objects;
    table->teardown = teardown;
}

bool shared_objects_boot(PhysAllocator *allocator, shared_object_teardown_t teardown)
{
    PhysRange slots;
    PhysRange objects;

    if (phys_allocate_aligned_range(allocator, SHARED_OBJECTS_CAPACITY * sizeof(ObjectPoolSlot),
                                    PHYS_FRAME_SIZE, &slots) != PhysOk ||
        phys_allocate_aligned_range(allocator, SHARED_OBJECTS_CAPACITY * sizeof(SharedObject),
                                    PHYS_FRAME_SIZE, &objects) != PhysOk) {
        return false;
    }

    shared_objects_init(&machine, phys_to_virt(slots.base), phys_to_virt(objects.base),
                        SHARED_OBJECTS_CAPACITY, teardown);

    return true;
}

SharedObjects *shared_objects_machine(void)
{
    return &machine;
}

/*
 * Names are compared as they were given: a name in another case opens
 * nothing (Q100SYNC e_case, m_case, s_case). A freed object has no
 * references and no name, so it is never found.
 */
static SharedObject *find_name(SharedObjects *table, const char *name)
{
    for (uint32_t i = 0; i < table->pool.capacity; i++) {
        SharedObject *object = &table->objects[i];

        if (object->references != 0 && object->name[0] != '\0' && strcmp(object->name, name) == 0) {
            return object;
        }
    }

    return NULL;
}

shared_objects_result_t shared_objects_open(SharedObjects *table, shared_object_type_t type,
                                            const char *name, SharedObject **object_out,
                                            bool *existed_out)
{
    size_t length = strlen(name);

    *existed_out = false;

    if (length >= SHARED_OBJECT_NAME_SIZE) {
        return SharedObjectsNameTooLong;
    }

    if (length != 0) {
        SharedObject *named = find_name(table, name);

        if (named != NULL) {
            if (named->type != type) {
                return SharedObjectsWrongType;
            }

            named->references++;
            *object_out = named;
            *existed_out = true;

            return SharedObjectsOk;
        }
    }

    ObjectPoolRef ref;
    SharedObject *object = object_pool_alloc(&table->pool, (uint32_t) type, MACHINE_OWNER, &ref);

    if (object == NULL) {
        return SharedObjectsFull;
    }

    memset(object, 0, sizeof(*object));
    object->type = type;
    object->references = 1;
    object->ref = ref;
    memcpy(object->name, name, length + 1);
    *object_out = object;

    return SharedObjectsOk;
}

SharedObject *shared_objects_find(SharedObjects *table, shared_object_type_t type, const char *name)
{
    if (name[0] == '\0') {
        return NULL;
    }

    SharedObject *object = find_name(table, name);

    if (object == NULL || object->type != type) {
        return NULL;
    }

    object->references++;

    return object;
}

bool shared_objects_named(SharedObjects *table, const char *name)
{
    return name[0] != '\0' && find_name(table, name) != NULL;
}

void shared_objects_hold(SharedObject *object)
{
    object->references++;
}

bool shared_objects_release(SharedObjects *table, SharedObject *object)
{
    if (--object->references != 0) {
        return false;
    }

    if (table->teardown != NULL) {
        table->teardown(object);
    }

    object->name[0] = '\0';
    object_pool_free(&table->pool, object->ref);

    return true;
}

SharedObject *shared_objects_next(SharedObjects *table, shared_object_type_t type,
                                  const SharedObject *after)
{
    uint32_t index = after != NULL ? (uint32_t) (after - table->objects) + 1U : 0U;

    for (; index < table->pool.capacity; index++) {
        if (table->pool.slots[index].used && table->objects[index].type == type) {
            return &table->objects[index];
        }
    }

    return NULL;
}

uint32_t shared_objects_live(const SharedObjects *table)
{
    return object_pool_live(&table->pool);
}
