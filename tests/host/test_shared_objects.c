/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "shared_objects.h"

#define SMALL_CAPACITY 3U

static ObjectPoolSlot slots[SMALL_CAPACITY];
static SharedObject objects[SMALL_CAPACITY];
static SharedObjects table;

static void test_unnamed(void)
{
    SharedObject *first = NULL;
    SharedObject *second = NULL;
    bool existed = true;

    shared_objects_init(&table, slots, objects, SMALL_CAPACITY, NULL);

    host_expect("an unnamed object is made",
                shared_objects_open(&table, SharedObjectEvent, "", &first, &existed) ==
                        SharedObjectsOk &&
                    !existed && first->references == 1);
    host_expect("and another is a second object",
                shared_objects_open(&table, SharedObjectEvent, "", &second, &existed) ==
                        SharedObjectsOk &&
                    !existed && second != first);
    host_expect("neither can be found by name",
                shared_objects_find(&table, SharedObjectEvent, "") == NULL);
    host_expect_u32("two alive", shared_objects_live(&table), 2);

    host_expect("the last reference frees one", shared_objects_release(&table, first));
    host_expect("and the other", shared_objects_release(&table, second));
    host_expect_u32("none alive", shared_objects_live(&table), 0);
}

/* What a file's mappings are found by (ADR-201): the live ones of a type, none freed. */
static void test_next(void)
{
    SharedObject *first = NULL;
    SharedObject *event = NULL;
    SharedObject *second = NULL;
    bool existed = true;

    shared_objects_init(&table, slots, objects, SMALL_CAPACITY, NULL);
    shared_objects_open(&table, SharedObjectMapping, "", &first, &existed);
    shared_objects_open(&table, SharedObjectEvent, "", &event, &existed);
    shared_objects_open(&table, SharedObjectMapping, "", &second, &existed);

    host_expect("the first mapping comes first",
                shared_objects_next(&table, SharedObjectMapping, NULL) == first);
    host_expect("then the second, the event passed over",
                shared_objects_next(&table, SharedObjectMapping, first) == second);
    host_expect("and nothing after the last",
                shared_objects_next(&table, SharedObjectMapping, second) == NULL);

    shared_objects_release(&table, first);
    host_expect("a freed one is not found",
                shared_objects_next(&table, SharedObjectMapping, NULL) == second);

    shared_objects_release(&table, event);
    shared_objects_release(&table, second);
    host_expect("none in an empty table",
                shared_objects_next(&table, SharedObjectMapping, NULL) == NULL);
}

static void test_named(void)
{
    SharedObject *made = NULL;
    SharedObject *again = NULL;
    SharedObject *other = NULL;
    bool existed = true;

    shared_objects_init(&table, slots, objects, SMALL_CAPACITY, NULL);

    host_expect("a named object is made", shared_objects_open(&table, SharedObjectEvent, "W95T",
                                                              &made, &existed) == SharedObjectsOk &&
                                              !existed);
    host_expect("the same name opens it again, and says so",
                shared_objects_open(&table, SharedObjectEvent, "W95T", &again, &existed) ==
                        SharedObjectsOk &&
                    existed && again == made && made->references == 2);
    host_expect("another type cannot have the name",
                shared_objects_open(&table, SharedObjectMapping, "W95T", &other, &existed) ==
                    SharedObjectsWrongType);
    host_expect("nor be found by it",
                shared_objects_find(&table, SharedObjectMapping, "W95T") == NULL);
    host_expect("the name is matched as given",
                shared_objects_find(&table, SharedObjectEvent, "w95t") == NULL);
    host_expect("a name is known whatever its object's type",
                shared_objects_named(&table, "W95T") && !shared_objects_named(&table, "w95t") &&
                    !shared_objects_named(&table, ""));
    host_expect("found by type and name, with a reference",
                shared_objects_find(&table, SharedObjectEvent, "W95T") == made &&
                    made->references == 3);

    shared_objects_hold(made);
    host_expect("a reference held is one more", made->references == 4);
    host_expect("three go back without freeing it", !shared_objects_release(&table, made) &&
                                                        !shared_objects_release(&table, made) &&
                                                        !shared_objects_release(&table, made));
    host_expect("the last frees it", shared_objects_release(&table, made));
    host_expect("and its name with it",
                shared_objects_find(&table, SharedObjectEvent, "W95T") == NULL);
    host_expect("so the name makes a new object",
                shared_objects_open(&table, SharedObjectMapping, "W95T", &other, &existed) ==
                        SharedObjectsOk &&
                    !existed && other->type == SharedObjectMapping);
    shared_objects_release(&table, other);
}

static void test_limits(void)
{
    char long_name[SHARED_OBJECT_NAME_SIZE + 1];
    SharedObject *made[SMALL_CAPACITY];
    SharedObject *one_more = NULL;
    bool existed;

    shared_objects_init(&table, slots, objects, SMALL_CAPACITY, NULL);
    memset(long_name, 'n', SHARED_OBJECT_NAME_SIZE);
    long_name[SHARED_OBJECT_NAME_SIZE] = '\0';

    host_expect("a name with no room for its terminator is refused",
                shared_objects_open(&table, SharedObjectEvent, long_name, &one_more, &existed) ==
                    SharedObjectsNameTooLong);

    long_name[SHARED_OBJECT_NAME_SIZE - 1] = '\0';
    host_expect("one that just fits is not",
                shared_objects_open(&table, SharedObjectEvent, long_name, &made[0], &existed) ==
                    SharedObjectsOk);
    host_expect("the table fills", shared_objects_open(&table, SharedObjectEvent, "", &made[1],
                                                       &existed) == SharedObjectsOk &&
                                       shared_objects_open(&table, SharedObjectEvent, "", &made[2],
                                                           &existed) == SharedObjectsOk);
    host_expect("and refuses one more",
                shared_objects_open(&table, SharedObjectEvent, "", &one_more, &existed) ==
                    SharedObjectsFull);
    host_expect("a full table still opens a name it has",
                shared_objects_open(&table, SharedObjectEvent, long_name, &one_more, &existed) ==
                        SharedObjectsOk &&
                    one_more == made[0]);

    shared_objects_release(&table, one_more);
    shared_objects_release(&table, made[1]);
    host_expect("a freed slot is made again",
                shared_objects_open(&table, SharedObjectEvent, "", &made[1], &existed) ==
                    SharedObjectsOk);
}

void test_shared_objects(void)
{
    test_unnamed();
    test_next();
    test_named();
    test_limits();
}
