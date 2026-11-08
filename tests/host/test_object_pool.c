/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include "object_pool.h"

#define CAPACITY 4U

#define TYPE_A 1U
#define TYPE_B 2U

#define OWNER_1 11U
#define OWNER_2 22U

typedef struct
{
    uint32_t value;
    uint32_t more;
} Object;

static ObjectPool pool;
static ObjectPoolSlot slots[CAPACITY];
static Object objects[CAPACITY];

static void reset(void)
{
    object_pool_init(&pool, slots, objects, sizeof(objects[0]), CAPACITY);
}

static void test_alloc_find_free(void)
{
    reset();

    ObjectPoolRef ref;
    Object *object = object_pool_alloc(&pool, TYPE_A, OWNER_1, &ref);

    host_expect("allocated", object != NULL);
    host_expect_u32("the first slot first", ref.index, 0);
    host_expect_u32("at generation 0", ref.generation, 0);
    host_expect_u32("one live", object_pool_live(&pool), 1);
    host_expect("zeroed", object->value == 0 && object->more == 0);

    object->value = 0x1234;

    host_expect("found by name", object_pool_find(&pool, ref, TYPE_A, OWNER_1) == object);
    host_expect("found as any type",
                object_pool_find(&pool, ref, OBJECT_POOL_ANY, OWNER_1) == object);
    host_expect("found for any owner",
                object_pool_find(&pool, ref, TYPE_A, OBJECT_POOL_ANY) == object);
    host_expect("not as another type", object_pool_find(&pool, ref, TYPE_B, OWNER_1) == NULL);
    host_expect("not for another owner", object_pool_find(&pool, ref, TYPE_A, OWNER_2) == NULL);

    ObjectPoolRef wrong = {ref.index, ref.generation + 1};
    ObjectPoolRef outside = {CAPACITY, 0};

    host_expect("not by a future generation",
                object_pool_find(&pool, wrong, OBJECT_POOL_ANY, OBJECT_POOL_ANY) == NULL);
    host_expect("not past the end",
                object_pool_find(&pool, outside, OBJECT_POOL_ANY, OBJECT_POOL_ANY) == NULL);

    host_expect("freed", object_pool_free(&pool, ref));
    host_expect_u32("none live", object_pool_live(&pool), 0);
    host_expect("gone once freed",
                object_pool_find(&pool, ref, OBJECT_POOL_ANY, OBJECT_POOL_ANY) == NULL);
    host_expect("not freed twice", !object_pool_free(&pool, ref));
}

static void test_stale_names(void)
{
    reset();

    ObjectPoolRef first;
    ObjectPoolRef refs[CAPACITY];

    object_pool_alloc(&pool, TYPE_A, OWNER_1, &first);
    object_pool_free(&pool, first);

    /* Every other slot is used before the freed one comes back. */
    for (uint32_t i = 0; i < CAPACITY; i++) {
        host_expect("allocated", object_pool_alloc(&pool, TYPE_A, OWNER_1, &refs[i]) != NULL);
    }

    host_expect_u32("the freed slot last", refs[CAPACITY - 1].index, first.index);
    host_expect_u32("at the next generation", refs[CAPACITY - 1].generation, first.generation + 1);
    host_expect("the old name finds nothing",
                object_pool_find(&pool, first, OBJECT_POOL_ANY, OBJECT_POOL_ANY) == NULL);
    host_expect("the old name frees nothing", !object_pool_free(&pool, first));
    host_expect("the new name still works",
                object_pool_find(&pool, refs[CAPACITY - 1], TYPE_A, OWNER_1) != NULL);

    ObjectPoolRef extra;

    host_expect("a full pool refuses", object_pool_alloc(&pool, TYPE_A, OWNER_1, &extra) == NULL);
    host_expect_u32("the high water", object_pool_high_water(&pool), CAPACITY);
}

static void test_fifo_reuse(void)
{
    reset();

    ObjectPoolRef refs[CAPACITY];

    for (uint32_t i = 0; i < CAPACITY; i++) {
        object_pool_alloc(&pool, TYPE_A, OWNER_1, &refs[i]);
    }

    object_pool_free(&pool, refs[2]);
    object_pool_free(&pool, refs[0]);

    ObjectPoolRef next;

    object_pool_alloc(&pool, TYPE_A, OWNER_1, &next);
    host_expect_u32("the one freed first comes back first", next.index, 2);
    object_pool_alloc(&pool, TYPE_A, OWNER_1, &next);
    host_expect_u32("then the other", next.index, 0);
}

static void test_retirement(void)
{
    reset();

    ObjectPoolRef ref;

    object_pool_alloc(&pool, TYPE_A, OWNER_1, &ref);
    object_pool_free(&pool, ref);

    /* Stand in for 65535 reuses of slot 0. */
    slots[0].generation = OBJECT_POOL_GENERATION_MAX;

    ObjectPoolRef others[CAPACITY - 1];

    for (uint32_t i = 0; i < CAPACITY - 1; i++) {
        object_pool_alloc(&pool, TYPE_A, OWNER_1, &others[i]);
    }

    object_pool_alloc(&pool, TYPE_A, OWNER_1, &ref);
    host_expect_u32("slot 0 at its last generation", ref.index, 0);
    host_expect_u32("which is the maximum", ref.generation, OBJECT_POOL_GENERATION_MAX);

    host_expect("freed", object_pool_free(&pool, ref));
    host_expect_u32("and retired", object_pool_retired(&pool), 1);

    for (uint32_t i = 0; i < CAPACITY - 1; i++) {
        object_pool_free(&pool, others[i]);
    }

    ObjectPoolRef again[CAPACITY];
    uint32_t allocated = 0;

    while (allocated < CAPACITY &&
           object_pool_alloc(&pool, TYPE_A, OWNER_1, &again[allocated]) != NULL) {
        host_expect("never slot 0 again", again[allocated].index != 0);
        allocated++;
    }

    host_expect_u32("one slot fewer", allocated, CAPACITY - 1);
}

static uint32_t released_sum;

static void count_release(void *object, void *context)
{
    (void) context;
    released_sum += ((Object *) object)->value;
}

static void test_release_owner(void)
{
    reset();

    ObjectPoolRef a;
    ObjectPoolRef b;
    ObjectPoolRef c;

    ((Object *) object_pool_alloc(&pool, TYPE_A, OWNER_1, &a))->value = 1;
    ((Object *) object_pool_alloc(&pool, TYPE_B, OWNER_2, &b))->value = 10;
    ((Object *) object_pool_alloc(&pool, TYPE_B, OWNER_1, &c))->value = 100;

    released_sum = 0;
    host_expect_u32("two released", object_pool_release_owner(&pool, OWNER_1, count_release, NULL),
                    2);
    host_expect_u32("each seen once", released_sum, 101);
    host_expect_u32("one live", object_pool_live(&pool), 1);
    host_expect("the other owner's kept", object_pool_find(&pool, b, TYPE_B, OWNER_2) != NULL);
    host_expect("the released gone",
                object_pool_find(&pool, a, OBJECT_POOL_ANY, OBJECT_POOL_ANY) == NULL);
    host_expect_u32("none left to release", object_pool_release_owner(&pool, OWNER_1, NULL, NULL),
                    0);
}

/* A slot taken by name leaves the free list wherever it was in it. */
static void test_alloc_at(void)
{
    ObjectPoolRef refs[CAPACITY];
    ObjectPoolRef extra;

    reset();
    ObjectPoolRef middle = {2, 5};
    Object *object = object_pool_alloc_at(&pool, middle, TYPE_A, OWNER_1);

    host_expect("taken from the middle", object != NULL);
    host_expect("found by that name", object_pool_find(&pool, middle, TYPE_A, OWNER_1) == object);
    host_expect("not twice", object_pool_alloc_at(&pool, middle, TYPE_A, OWNER_1) == NULL);
    for (uint32_t i = 0; i < CAPACITY - 1; i++) {
        host_expect("the others still come", object_pool_alloc(&pool, TYPE_A, OWNER_1, &refs[i]));
        host_expect("never the slot taken", refs[i].index != 2);
    }
    host_expect("then the pool is full", object_pool_alloc(&pool, TYPE_A, OWNER_1, &extra) == NULL);
    host_expect_u32("all live", object_pool_live(&pool), CAPACITY);

    reset();
    ObjectPoolRef tail = {CAPACITY - 1, 0};

    host_expect("taken from the tail", object_pool_alloc_at(&pool, tail, TYPE_A, OWNER_1));
    for (uint32_t i = 0; i < CAPACITY - 1; i++) {
        object_pool_alloc(&pool, TYPE_A, OWNER_1, &refs[i]);
    }
    host_expect("freed", object_pool_free(&pool, tail));
    host_expect("the tail comes back last", object_pool_alloc(&pool, TYPE_A, OWNER_1, &extra) &&
                                                extra.index == CAPACITY - 1 &&
                                                extra.generation == 1);

    reset();
    ObjectPoolRef head = {0, 0};

    host_expect("taken from the head", object_pool_alloc_at(&pool, head, TYPE_A, OWNER_1));
    object_pool_alloc(&pool, TYPE_A, OWNER_1, &extra);
    host_expect_u32("the next one after it", extra.index, 1);
    object_pool_free(&pool, head);
    host_expect("never back to a generation already used",
                object_pool_alloc_at(&pool, head, TYPE_A, OWNER_1) == NULL);

    ObjectPoolRef past = {0, OBJECT_POOL_GENERATION_MAX + 1};
    ObjectPoolRef outside = {CAPACITY, 0};

    host_expect("not past the last generation",
                object_pool_alloc_at(&pool, past, TYPE_A, OWNER_1) == NULL);
    host_expect("not outside the pool",
                object_pool_alloc_at(&pool, outside, TYPE_A, OWNER_1) == NULL);

    reset();
    slots[1].generation = OBJECT_POOL_GENERATION_MAX;
    ObjectPoolRef last = {1, OBJECT_POOL_GENERATION_MAX};

    host_expect("the last generation", object_pool_alloc_at(&pool, last, TYPE_A, OWNER_1));
    object_pool_free(&pool, last);
    host_expect("a retired slot is never taken",
                object_pool_alloc_at(&pool, last, TYPE_A, OWNER_1) == NULL);
}

void test_object_pool(void)
{
    test_alloc_find_free();
    test_alloc_at();
    test_stale_names();
    test_fifo_reuse();
    test_retirement();
    test_release_owner();
}
