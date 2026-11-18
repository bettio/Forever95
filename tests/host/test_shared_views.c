/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include "shared_views.h"

#define WINDOW_BASE 0x80400000U
#define WINDOW_SIZE (8U * SHARED_VIEWS_GRANULE)

static SharedViews views;
static ObjectPoolSlot slots[4];
static SharedObject objects[4];
static SharedObjects table;
static uint32_t torn_down;

static void count_teardown(SharedObject *object)
{
    (void) object;
    torn_down++;
}

static void test_window(void)
{
    uint32_t first = 0;
    uint32_t second = 0;
    uint32_t third = 0;
    uint32_t again = 0;

    shared_views_init(&views, WINDOW_BASE, WINDOW_SIZE);

    host_expect("a page takes the first granule",
                shared_views_reserve(&views, 0x1000U, &first) && first == WINDOW_BASE);
    host_expect("a granule and a byte take the next two",
                shared_views_reserve(&views, SHARED_VIEWS_GRANULE + 1U, &second) &&
                    second == WINDOW_BASE + SHARED_VIEWS_GRANULE);
    host_expect("what is left is five granules",
                !shared_views_reserve(&views, 6U * SHARED_VIEWS_GRANULE, &third) &&
                    shared_views_reserve(&views, 5U * SHARED_VIEWS_GRANULE, &third) &&
                    third == WINDOW_BASE + 3U * SHARED_VIEWS_GRANULE);
    host_expect("a full window refuses even a byte", !shared_views_reserve(&views, 1U, &again));
    host_expect("nothing is not a size", !shared_views_reserve(&views, 0U, &again));

    shared_views_unreserve(&views, second, SHARED_VIEWS_GRANULE + 1U);
    host_expect("the run given back is found again, lowest first",
                shared_views_reserve(&views, 1U, &again) && again == second);
    host_expect("and the rest of it after",
                shared_views_reserve(&views, 1U, &again) && again == second + SHARED_VIEWS_GRANULE);
}

static void test_views(void)
{
    SharedObject *mapping = NULL;
    SharedObject *other = NULL;
    bool existed;

    shared_views_init(&views, WINDOW_BASE, WINDOW_SIZE);
    shared_objects_init(&table, slots, objects, 4, count_teardown);
    torn_down = 0;
    shared_objects_open(&table, SharedObjectMapping, "", &mapping, &existed);
    mapping->as.mapping.base = WINDOW_BASE;
    mapping->as.mapping.size = 0x3000U;

    host_expect("a view is counted", shared_views_add(&views, 1, WINDOW_BASE, 0x1000U, mapping) &&
                                         shared_views_live(&views) == 1);
    host_expect("a view holds no more than its own length",
                shared_views_holding(&views, 1, WINDOW_BASE + 0xFFFU) != NULL &&
                    shared_views_holding(&views, 1, WINDOW_BASE + 0x1000U) == NULL);
    host_expect("a second at the same place is counted on it",
                shared_views_add(&views, 1, WINDOW_BASE, 0x3000U, mapping) &&
                    shared_views_live(&views) == 2);
    host_expect("and the longer of the two lengths stands",
                shared_views_add(&views, 1, WINDOW_BASE, 0x2000U, mapping) &&
                    shared_views_holding(&views, 1, WINDOW_BASE + 0x2FFFU) != NULL &&
                    shared_views_remove(&views, 1, WINDOW_BASE) == mapping);
    host_expect("one in another process is its own",
                shared_views_add(&views, 2, WINDOW_BASE, 0x3000U, mapping) &&
                    shared_views_live(&views) == 3);

    host_expect("a view holds the mapping's bytes",
                shared_views_holding(&views, 1, WINDOW_BASE + 0x2FFFU) != NULL);
    host_expect("but none past them",
                shared_views_holding(&views, 1, WINDOW_BASE + 0x3000U) == NULL);
    host_expect("nor another process's", shared_views_holding(&views, 3, WINDOW_BASE) == NULL);

    host_expect("each unmap takes one", shared_views_remove(&views, 1, WINDOW_BASE) == mapping &&
                                            shared_views_remove(&views, 1, WINDOW_BASE) == mapping);
    host_expect("and there is none left to take",
                shared_views_remove(&views, 1, WINDOW_BASE) == NULL &&
                    shared_views_holding(&views, 1, WINDOW_BASE) == NULL);

    /* The one reference the mapping was made with stands for process 2's view. */
    host_expect("a reaped process's views go back, and the mapping with them",
                (shared_views_release_process(&views, &table, 2), shared_views_live(&views) == 0) &&
                    torn_down == 1 && shared_objects_live(&table) == 0);

    shared_objects_open(&table, SharedObjectMapping, "", &other, &existed);
    for (uint32_t i = 0; i < SHARED_VIEWS_RECORDS; i++) {
        shared_views_add(&views, i + 1, WINDOW_BASE, 0x1000U, other);
    }
    host_expect("the table refuses a view at a new place once full",
                !shared_views_add(&views, SHARED_VIEWS_RECORDS + 1, WINDOW_BASE, 0x1000U, other));
    host_expect("but still counts one where it has one",
                shared_views_add(&views, 1, WINDOW_BASE, 0x1000U, other));
}

void test_shared_views(void)
{
    test_window();
    test_views();
}
