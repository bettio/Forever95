/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <stdlib.h>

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

/* Two parts past the arrays, the second cut short: room for 4 + 3 + 2. */
#define PART 3U
#define PARTS 2U
#define MOST (CAPACITY + PART + 2U)

static ObjectPoolPart parts[PARTS];

/* Memory for the parts, counted, and refused when a test says so. */
typedef struct
{
    uint32_t held;
    uint32_t asked;
    bool refuses;
} Room;

static Room room;

static void *room_for(void *old, size_t old_bytes, size_t bytes, size_t *size_out, void *context)
{
    Room *asked = context;

    if (bytes == 0) {
        host_expect("given back whole",
                    old_bytes == PART * (sizeof(Object) + sizeof(ObjectPoolSlot)) + 100U);
        free(old);
        asked->held--;
        return NULL;
    }
    asked->asked++;
    if (asked->refuses) {
        return NULL;
    }
    asked->held++;
    /* More than was asked for, as whole frames are. */
    *size_out = bytes + 100U;

    return calloc(1, *size_out);
}

static void reset_growing(void)
{
    reset();
    room = (Room) {0, 0, false};
    for (uint32_t i = 0; i < PARTS; i++) {
        parts[i] = (ObjectPoolPart) {NULL, 0, 0, 0};
    }
    object_pool_grow_by(&pool, parts, PART, MOST, room_for, &room);
}

static uint32_t taken(Object **found, ObjectPoolRef *refs, uint32_t count)
{
    uint32_t made = 0;

    while (made < count) {
        Object *object = object_pool_alloc(&pool, TYPE_A, OWNER_1, &refs[made]);

        if (object == NULL) {
            break;
        }
        host_expect("zeroed", object->value == 0 && object->more == 0);
        object->value = 100U + refs[made].index;
        object->more = ~object->value;
        found[made++] = object;
    }

    return made;
}

/* Memory only once the arrays are full, a part at a time, and nothing moves. */
static void test_grows(void)
{
    ObjectPoolRef refs[MOST + 1U];
    Object *found[MOST + 1U];

    reset_growing();
    host_expect_u32("the arrays' own", taken(found, refs, CAPACITY), CAPACITY);
    host_expect_u32("  ask for nothing", room.asked, 0);
    host_expect_u32("then as many as there can be", taken(&found[CAPACITY], &refs[CAPACITY], MOST),
                    MOST - CAPACITY);
    host_expect_u32("  in two parts", room.held, 2);
    host_expect_u32("  asked for once each", room.asked, 2);
    host_expect_u32("all live", object_pool_live(&pool), MOST);
    host_expect_u32("the high water", object_pool_high_water(&pool), MOST);

    for (uint32_t i = 0; i < MOST; i++) {
        host_expect_u32("in order", refs[i].index, i);
        host_expect("found where it was made",
                    object_pool_find(&pool, refs[i], TYPE_A, OWNER_1) == found[i]);
        host_expect("with what was put there",
                    found[i]->value == 100U + i && found[i]->more == ~(100U + i));
    }

    ObjectPoolRef outside = {MOST, 0};

    host_expect("not past the end",
                object_pool_find(&pool, outside, OBJECT_POOL_ANY, OBJECT_POOL_ANY) == NULL);
}

/* A pool that gets its first arrays itself keeps them, whatever comes and goes in them. */
static void test_boots(void)
{
    ObjectPoolRef refs[CAPACITY];
    Object *found[CAPACITY];

    room = (Room) {0, 0, false};
    host_expect("a pool's own arrays",
                object_pool_boot(&pool, sizeof(Object), CAPACITY, room_for, &room));
    host_expect_u32("  one for the slots, one for the objects", room.held, 2);
    host_expect_u32("  hold as many as were asked for", taken(found, refs, CAPACITY), CAPACITY);
    host_expect("  and no more", object_pool_alloc(&pool, TYPE_A, OWNER_1, &refs[0]) == NULL);
    (void) object_pool_release_owner(&pool, OWNER_1, NULL, NULL);
    host_expect_u32("  and stay once all have gone", room.held, 2);
    free(pool.slots);
    free(pool.storage);

    room.refuses = true;
    host_expect("none without memory",
                !object_pool_boot(&pool, sizeof(Object), CAPACITY, room_for, &room));
}

/*
 * A part goes back when its last object goes, but for the part that emptied
 * last, which stays while anything is live; and a name given before then
 * finds nothing after the part has memory again.
 */
static void test_parts_given_back(void)
{
    ObjectPoolRef refs[MOST];
    ObjectPoolRef again[MOST];
    Object *found[MOST];

    reset_growing();
    (void) taken(found, refs, CAPACITY + PART);
    for (uint32_t i = 0; i < PART; i++) {
        host_expect("freed", object_pool_free(&pool, refs[CAPACITY + i]));
    }
    host_expect_u32("the part that emptied last stays", room.held, 1);
    (void) taken(found, again, PART);
    host_expect("  its slots at their next names",
                again[0].index == CAPACITY && again[0].generation == 1);
    host_expect_u32("  no memory asked for", room.asked, 1);

    (void) taken(found, &again[PART], 2);
    host_expect_u32("a second part", room.held, 2);
    for (uint32_t i = 0; i < PART; i++) {
        (void) object_pool_free(&pool, again[i]);
    }
    host_expect_u32("the first is the one kept", room.held, 2);
    (void) object_pool_free(&pool, again[PART]);
    host_expect_u32("one of the second gone changes nothing", room.held, 2);
    (void) object_pool_free(&pool, again[PART + 1U]);
    host_expect_u32("then the second is kept and the first goes", room.held, 1);
    host_expect("  its slots off the free list with it",
                taken(found, again, 2) == 2 && again[0].index == CAPACITY + PART &&
                    again[1].index == CAPACITY + PART + 1U);

    ObjectPoolRef back[PART];

    host_expect_u32("the first has memory again", taken(found, back, PART), PART);
    host_expect_u32("  a part more", room.held, 2);
    host_expect("  past every name it gave", back[0].index == CAPACITY && back[0].generation == 2);
    for (uint32_t i = 0; i < PART; i++) {
        host_expect("  the first names find nothing",
                    object_pool_find(&pool, refs[CAPACITY + i], OBJECT_POOL_ANY, OBJECT_POOL_ANY) ==
                        NULL);
    }

    host_expect_u32("an owner's end leaves none",
                    object_pool_release_owner(&pool, OWNER_1, NULL, NULL), MOST);
    host_expect_u32("  no memory held", room.held, 0);
    host_expect("nothing found in a part without memory",
                object_pool_find(&pool, back[0], OBJECT_POOL_ANY, OBJECT_POOL_ANY) == NULL);
    host_expect("  nor taken there by name",
                object_pool_alloc_at(&pool, (ObjectPoolRef) {CAPACITY, 9}, TYPE_A, OWNER_1) ==
                    NULL);
    host_expect_u32("and the arrays serve as before", taken(found, refs, CAPACITY), CAPACITY);
    host_expect_u32("  no memory held", room.held, 0);
}

/* The last object of all takes the part kept with it, whichever is freed last. */
static void test_last_object(void)
{
    ObjectPoolRef refs[CAPACITY + 1U];
    Object *found[CAPACITY + 1U];

    reset_growing();
    (void) taken(found, refs, CAPACITY + 1U);
    (void) object_pool_free(&pool, refs[CAPACITY]);
    host_expect_u32("kept while others live", room.held, 1);
    for (uint32_t i = 0; i < CAPACITY; i++) {
        (void) object_pool_free(&pool, refs[i]);
    }
    host_expect_u32("gone with the last", room.held, 0);
}

static void test_no_memory(void)
{
    ObjectPoolRef refs[CAPACITY];
    ObjectPoolRef extra;
    Object *found[CAPACITY];

    reset_growing();
    (void) taken(found, refs, CAPACITY);
    room.refuses = true;
    host_expect("no memory, no object", object_pool_alloc(&pool, TYPE_A, OWNER_1, &extra) == NULL);
    host_expect_u32("  and nothing counted", object_pool_live(&pool), CAPACITY);
    host_expect("a freed slot still comes back",
                object_pool_free(&pool, refs[1]) &&
                    object_pool_alloc(&pool, TYPE_A, OWNER_1, &extra) != NULL && extra.index == 1);
    room.refuses = false;
    host_expect("with memory again it grows",
                object_pool_alloc(&pool, TYPE_A, OWNER_1, &extra) != NULL &&
                    extra.index == CAPACITY);
    (void) object_pool_release_owner(&pool, OWNER_1, NULL, NULL);
}

/* A part whose names are used up is passed over, as a retired slot is. */
static void test_part_retired(void)
{
    ObjectPoolRef refs[CAPACITY + PART];
    ObjectPoolRef extra;
    Object *found[CAPACITY + PART];

    reset_growing();
    /* Stand in for 65535 reuses of the first part's slots. */
    parts[0].generation = OBJECT_POOL_GENERATION_MAX;
    (void) taken(found, refs, CAPACITY + 1U);
    host_expect_u32("the last names of the first part", refs[CAPACITY].generation,
                    OBJECT_POOL_GENERATION_MAX);
    (void) object_pool_release_owner(&pool, OWNER_1, NULL, NULL);
    host_expect_u32("  given back", room.held, 0);

    (void) taken(found, refs, CAPACITY);
    host_expect("the second part comes instead",
                object_pool_alloc(&pool, TYPE_A, OWNER_1, &extra) != NULL &&
                    extra.index == CAPACITY + PART && extra.generation == 0);
    (void) object_pool_release_owner(&pool, OWNER_1, NULL, NULL);
}

/* A process's objects go wherever they are; a part another's object is in stays. */
static void test_release_across_parts(void)
{
    ObjectPoolRef refs[MOST];
    ObjectPoolRef other = {0, 0};
    Object *found[MOST];

    reset_growing();
    (void) taken(found, refs, CAPACITY + PART - 1U);

    Object *kept = object_pool_alloc(&pool, TYPE_B, OWNER_2, &other);

    kept->value = 5;
    (void) taken(found, refs, 2);
    released_sum = 0;
    host_expect_u32("eight released",
                    object_pool_release_owner(&pool, OWNER_1, count_release, NULL), MOST - 1U);
    host_expect_u32("each seen once", released_sum,
                    100U * (MOST - 1U) + (MOST - 1U) * MOST / 2U - other.index);
    host_expect_u32("the other's part stays", room.held, 1);
    host_expect("  and its object where it was",
                object_pool_find(&pool, other, TYPE_B, OWNER_2) == kept && kept->value == 5);
    host_expect("  freed, it takes the part with it",
                object_pool_free(&pool, other) && room.held == 0);
}

/* Every live object once, or those of a type, parts with no memory passed over. */
static void test_next(void)
{
    ObjectPoolRef refs[MOST];
    Object *found[MOST];
    uint32_t cursor = 0;

    reset_growing();
    host_expect("none in an empty pool", object_pool_next(&pool, OBJECT_POOL_ANY, &cursor) == NULL);

    (void) taken(found, refs, MOST);
    for (uint32_t i = CAPACITY; i < CAPACITY + PART; i++) {
        (void) object_pool_free(&pool, refs[i]);
    }
    (void) object_pool_free(&pool, refs[1]);
    host_expect_u32("the end of an owner of nothing",
                    object_pool_release_owner(&pool, OWNER_2, NULL, NULL), 0);
    host_expect_u32("  gives the first part back, before the second", room.held, 1);
    cursor = 0;

    uint32_t seen = 0;
    const Object *object;

    while ((object = object_pool_next(&pool, OBJECT_POOL_ANY, &cursor)) != NULL) {
        seen = seen * 10U + (object->value - 100U);
    }
    host_expect_u32("each once, in order", seen, 2378U);

    ObjectPoolRef other;
    Object *typed = object_pool_alloc(&pool, TYPE_B, OWNER_1, &other);

    cursor = 0;
    host_expect("one of a type", object_pool_next(&pool, TYPE_B, &cursor) == typed);
    host_expect("  and no other", object_pool_next(&pool, TYPE_B, &cursor) == NULL);
    (void) object_pool_release_owner(&pool, OWNER_1, NULL, NULL);
}

/* What a walk finds with a part that is not the pool's, all its slots in use, at a number. */
static uint32_t walked_with_a_trap(uint32_t number)
{
    static struct
    {
        Object objects[PART];
        ObjectPoolSlot slots[PART];
    } trap;
    uint32_t cursor = 0;
    uint32_t seen = 0;

    for (uint32_t i = 0; i < PART; i++) {
        trap.slots[i] = (ObjectPoolSlot) {TYPE_A, OWNER_1, 0, 0, true, false};
    }
    parts[number].storage = (uint8_t *) &trap;
    while (object_pool_next(&pool, OBJECT_POOL_ANY, &cursor) != NULL) {
        seen++;
    }
    parts[number].storage = NULL;

    return seen;
}

/* However many parts there could be, a walk looks at none past the last with memory. */
static void test_walk_ends(void)
{
    ObjectPoolRef refs[MOST];
    Object *found[MOST];

    reset_growing();
    host_expect_u32("no part is looked at before there is one", walked_with_a_trap(0), 0);
    (void) taken(found, refs, CAPACITY + 1U);
    host_expect_u32("  nor one past the first", walked_with_a_trap(1), CAPACITY + 1U);

    (void) taken(&found[CAPACITY + 1U], &refs[CAPACITY + 1U], PARTS * PART);
    for (uint32_t i = MOST; i-- > CAPACITY;) {
        (void) object_pool_free(&pool, refs[i]);
    }
    host_expect_u32("  nor the second, once it has gone back", walked_with_a_trap(1), CAPACITY);

    reset_growing();
    (void) taken(found, refs, MOST);
    for (uint32_t i = CAPACITY; i < MOST; i++) {
        (void) object_pool_free(&pool, refs[i]);
    }
    host_expect_u32("the last part outlives the first", room.held, 1);
    (void) object_pool_release_owner(&pool, OWNER_1, NULL, NULL);
    host_expect_u32("  and with both gone, neither is looked at", walked_with_a_trap(0), 0);
}

void test_object_pool(void)
{
    test_alloc_find_free();
    test_alloc_at();
    test_stale_names();
    test_fifo_reuse();
    test_retirement();
    test_release_owner();
    test_boots();
    test_grows();
    test_parts_given_back();
    test_last_object();
    test_no_memory();
    test_part_retired();
    test_release_across_parts();
    test_next();
    test_walk_ends();
}
